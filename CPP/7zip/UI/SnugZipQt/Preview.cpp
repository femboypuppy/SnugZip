// Preview.cpp
// The file comes from snugz into memory, so names in the archive never become paths on the disk

#include "Preview.h"
#include "Engine.h"

#include <QBuffer>
#include <QDir>
#include <QFontDatabase>
#include <QImageReader>
#include <QLabel>
#include <QMimeDatabase>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QVBoxLayout>

static const qint64 kTextLimit = 64 * 1024;

// pictures below each other, as wide as the sidebar. A single picture also fits in its height
class Pages: public QWidget
{
public:
  QList<QImage> images;
  bool scrolls = false;

  void layout()
  {
    int height = 0;
    if (scrolls)
      for (const QImage &image : std::as_const(images))
        height += target(image).height() + 6;
    setMinimumHeight(height);
    update();
  }

protected:
  void resizeEvent(QResizeEvent *) override { layout(); }

  void paintEvent(QPaintEvent *) override
  {
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    int y = 0;
    for (const QImage &image : std::as_const(images))
    {
      const QSize size = target(image);
      const int top = scrolls ? y : (height() - size.height()) / 2;
      painter.drawImage(QRect(QPoint((width() - size.width()) / 2, top), size), image);
      y += size.height() + 6;
    }
  }

private:
  // never larger than the picture
  QSize target(const QImage &image) const
  {
    const QSize space(width(), scrolls ? QWIDGETSIZE_MAX : height());
    return image.width() <= space.width() && image.height() <= space.height() ?
        image.size() : image.size().scaled(space, Qt::KeepAspectRatio);
  }
};


Preview::Preview(QWidget *parent): QWidget(parent)
{
  setMinimumWidth(200);
  _message = new QLabel;
  _message->setAlignment(Qt::AlignCenter);
  _message->setWordWrap(true);

  _text = new QPlainTextEdit;
  _text->setReadOnly(true);
  _text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  _text->setFrameShape(QFrame::NoFrame);

  _pictures = new Pages;
  _scroll = new QScrollArea;
  _scroll->setWidget(_pictures);
  _scroll->setWidgetResizable(true);
  _scroll->setFrameShape(QFrame::NoFrame);

  const auto centered = [](QPushButton *button)
  {
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->addWidget(button, 0, Qt::AlignCenter);
    return page;
  };
  _play = new QPushButton;
  connect(_play, &QPushButton::clicked, this, [this] { play(); });
  _sound = centered(_play);
  _unlock = new QPushButton("&Show (needs the password)");
  connect(_unlock, &QPushButton::clicked, this, [this] { if (_onUnlock) _onUnlock(); });
  _locked = centered(_unlock);

  _pages = new QStackedWidget;
  for (QWidget *page : { static_cast<QWidget *>(_message), static_cast<QWidget *>(_text),
      static_cast<QWidget *>(_scroll), _sound, _locked })
    _pages->addWidget(page);

  _icon = new QLabel;
  _name = new QLabel;
  _details = new QLabel;
  for (QLabel *label : { _icon, _name, _details })
  {
    label->setAlignment(Qt::AlignHCenter);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText); // the name is from the archive
  }
  QFont bold = _name->font();
  bold.setBold(true);
  _name->setFont(bold);

  auto *layout = new QVBoxLayout(this);
  layout->addWidget(_pages, 1);
  layout->addWidget(_icon);
  layout->addWidget(_name);
  layout->addWidget(_details);
}


Preview::~Preview()
{
  stop(_process);
  stop(_player);
}


void Preview::stop(QProcess *&process)
{
  if (!process)
    return;
  process->disconnect();
  process->kill();
  process->waitForFinished(2000);
  process->deleteLater();
  process = nullptr;
}


void Preview::clear()
{
  stop(_process);
  stop(_player);
  _folder.reset(); // deletes the temporary files
  _soundFile.clear();
  _data.clear();
  _text->clear();
  _pictures->images.clear();
  _onUnlock = nullptr;
  showMessage(QString());
}


void Preview::describe(const QIcon &icon, const QString &name, const QString &details)
{
  _icon->setPixmap(icon.pixmap(48, 48));
  // a name without spaces must not make the sidebar wider
  QString wrapped = name;
  for (int i = 24; i < wrapped.size(); i += 25)
    wrapped.insert(i, QChar(0x200B));
  _name->setText(wrapped);
  _details->setText(details);
}


void Preview::showMessage(const QString &text)
{
  _message->setText(text);
  _pages->setCurrentWidget(_message);
}


void Preview::showLocked(std::function<void()> unlock)
{
  clear();
  _onUnlock = unlock;
  _pages->setCurrentWidget(_locked);
}


void Preview::showFile(const QString &archive, const QString &path, const QString &password, qint64 size)
{
  clear();
  const QMimeType mime = QMimeDatabase().mimeTypeForFile(path.section('/', -1), QMimeDatabase::MatchExtension);
  const Kind kind = mime.name().startsWith("image/") ? Kind::Picture :
      mime.name() == "application/pdf" ? Kind::Pdf :
      mime.name().startsWith("audio/") ? Kind::Sound : Kind::Text;
  // of a text only the start is read. Other files are needed complete
  const qint64 limit = (kind == Kind::Picture ? 30 : kind == Kind::Pdf ? 50 : 100) * qint64(1 << 20);
  if (kind != Kind::Text && size > limit)
  {
    showMessage("Too big to preview.\nDouble-click to open it.");
    return;
  }
  showMessage("Loading…");

  _process = new QProcess(this);
  QProcess *process = _process;
  connect(process, &QProcess::readyReadStandardOutput, this, [this, process, kind]
  {
    _data += process->readAllStandardOutput();
    if (kind == Kind::Text && _data.size() >= kTextLimit)
    {
      stop(_process);
      showText();
    }
  });
  const QString suffix = QFileInfo(path).suffix();
  connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
      [this, process, kind, suffix](int code, QProcess::ExitStatus status)
  {
    _data += process->readAllStandardOutput();
    process->deleteLater();
    _process = nullptr;
    if (status != QProcess::NormalExit || code != 0)
      showMessage("Cannot show this file.");
    else
      showData(kind, suffix);
  });
  Engine::start(*process, { "e", "-so", "-bso0", "-bsp0" }, { archive, path }, password);
}


void Preview::showData(Kind kind, const QString &suffix)
{
  if (kind == Kind::Text)
    showText();
  else if (kind == Kind::Picture)
  {
    QBuffer buffer(&_data);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    const QSize size = reader.size();
    if (size.width() > 2000 || size.height() > 2000)
      reader.setScaledSize(size.scaled(2000, 2000, Qt::KeepAspectRatio));
    const QImage image = reader.read();
    if (image.isNull())
      showMessage("Cannot show this picture.");
    else
      showPages({ image }, false);
  }
  else
  {
    _folder.reset(new QTemporaryDir);
    const QString file = _folder->filePath("file" + (suffix.isEmpty() ? QString() : '.' + suffix));
    QFile f(file);
    if (!f.open(QIODevice::WriteOnly) || f.write(_data) != _data.size())
    {
      showMessage("Cannot write a temporary file.");
      return;
    }
    f.close();
    if (kind == Kind::Pdf)
      drawPdf(file);
    else
    {
      _soundFile = file;
      _play->setText("&Play");
      _pages->setCurrentWidget(_sound);
    }
  }
  _data.clear();
}


void Preview::showText()
{
  const QByteArray start = _data.left(kTextLimit);
  const bool cut = _data.size() >= kTextLimit;
  _data.clear();
  if (start.contains('\0'))
  {
    showMessage("No preview for this kind of file.");
    return;
  }
  _text->setPlainText(QString::fromUtf8(start) + (cut ? "\n…" : ""));
  _pages->setCurrentWidget(_text);
}


void Preview::showPages(const QList<QImage> &images, bool fromPdf)
{
  _pictures->images = images;
  _pictures->scrolls = fromPdf;
  // always there for a PDF: it must not come and go when the width of the pages changes
  _scroll->setVerticalScrollBarPolicy(fromPdf ? Qt::ScrollBarAlwaysOn : Qt::ScrollBarAlwaysOff);
  _scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  _pages->setCurrentWidget(_scroll);
  _pictures->layout();
  _scroll->verticalScrollBar()->setValue(0);
}


// pdftoppm of poppler draws the pages. Desktop systems have it already
void Preview::drawPdf(const QString &file)
{
  const QString tool = QStandardPaths::findExecutable("pdftoppm");
  if (tool.isEmpty())
  {
    showMessage("To see PDF files here, install \"poppler\" (Arch) or \"poppler-utils\" (Debian, Ubuntu).");
    return;
  }
  _process = new QProcess(this);
  QProcess *process = _process;
  connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this, process]
  {
    process->deleteLater();
    _process = nullptr;
    QList<QImage> images;
    const QDir dir(_folder->path());
    for (const QString &name : dir.entryList({ "page-*.png" }, QDir::Files, QDir::Name))
      images << QImage(dir.filePath(name));
    if (images.isEmpty())
      showMessage("Cannot show this PDF.");
    else
      showPages(images, true);
  });
  process->setWorkingDirectory(_folder->path());
  // shortcut: the first 10 pages only, a double click opens the whole document
  process->start(tool, { "-png", "-f", "1", "-l", "10", "-scale-to-x", "700", "-scale-to-y", "-1", file, "page" });
}


// a program of the system plays the sound, so SnugZip needs no more libraries
void Preview::play()
{
  if (_player)
  {
    stop(_player);
    _play->setText("&Play");
    return;
  }
  QString tool = QStandardPaths::findExecutable("ffplay");
  QStringList args;
  if (!tool.isEmpty())
    // no network: a file from an archive can be a list of addresses
    args = QStringList{ "-nodisp", "-autoexit", "-loglevel", "error", "-protocol_whitelist", "file" };
  else
    tool = QStandardPaths::findExecutable("pw-play");
  if (tool.isEmpty())
    tool = QStandardPaths::findExecutable("paplay");
  if (tool.isEmpty())
  {
    showMessage("To play sound here, install \"ffmpeg\".");
    return;
  }
  _player = new QProcess(this);
  connect(_player, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this, [this]
  {
    _player->deleteLater();
    _player = nullptr;
    _play->setText("&Play");
  });
  _player->setStandardOutputFile(QProcess::nullDevice());
  _player->setStandardErrorFile(QProcess::nullDevice());
  _player->start(tool, args << _soundFile);
  _play->setText("&Stop");
}
