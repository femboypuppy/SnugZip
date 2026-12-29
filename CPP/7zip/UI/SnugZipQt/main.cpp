// main.cpp : the window of SnugZip for Linux. All work on archives is done by snugz (Engine.h)
// shortcut: the texts are only in English, use the translations of Qt when somebody asks for them

#include "Engine.h"
#include "../SnugZip/SnugZip.h"

#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QMimeDatabase>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolBar>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include <cstdio>

enum class Result { Ok, Failed, NeedPassword, Canceled };
enum Column { kName, kSize, kPacked, kModified };
enum Unit { kAuto, kBytes, kKB, kMB, kGB };
enum Conflict { kReplace, kSkip, kKeepBoth };

static const int kValueRole = Qt::UserRole;       // what a column is sorted by
static const int kDirRole = Qt::UserRole + 1;
static const int kPathRole = Qt::UserRole + 2;    // the path in the archive

// one for all windows: a window can show an archive that another one extracted
static QTemporaryDir &temporaryRoot()
{
  static QTemporaryDir dir;
  return dir;
}

static QString temporaryFolder()
{
  static int number = 0;
  const QString path = temporaryRoot().filePath(QString::number(++number));
  QDir().mkpath(path);
  return path;
}

static bool isArchiveName(const QString &name)
{
  static const QRegularExpression re(
      "\\.(7z|zip|rar|tar|gz|tgz|bz2|tbz|tbz2|xz|txz|zst|tzst|lzma|iso|cab|arj|lzh|wim|cpio|jar|apk|deb|rpm|001)$",
      QRegularExpression::CaseInsensitiveOption);
  return re.match(name).hasMatch();
}

static QString formatSize(qint64 value, int unit)
{
  const QLocale locale;
  if (unit == kAuto)
    return locale.formattedDataSize(value, 1, QLocale::DataSizeTraditionalFormat);
  if (unit == kBytes)
    return locale.toString(value) + " B";
  static const char * const names[] = { "KB", "MB", "GB" };
  const double divided = double(value) / double(qint64(1) << (10 * (unit - kBytes)));
  return locale.toString(divided, 'f', unit == kKB ? 1 : 2) + ' ' + names[unit - kKB];
}

// "name (1).ext", if "name.ext" is in the folder already
static QString freeName(const QString &path)
{
  const QFileInfo info(path);
  const QString suffix = info.suffix().isEmpty() || info.isDir() ? QString() : '.' + info.suffix();
  const QString base = info.filePath().left(info.filePath().size() - suffix.size());
  QString result = path;
  for (int i = 1; QFileInfo::exists(result) || QFileInfo(result).isSymLink(); i++)
    result = QString("%1 (%2)%3").arg(base).arg(i).arg(suffix);
  return result;
}

// moves a file or a folder, and merges folders that are there already
static bool moveTree(const QString &from, const QString &to, Conflict conflict)
{
  const QFileInfo source(from), target(to);
  if (!target.exists() && !target.isSymLink())
    return QDir().rename(from, to);
  if (source.isDir() && !source.isSymLink() && target.isDir() && !target.isSymLink())
  {
    bool ok = true;
    for (const QString &name : QDir(from).entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot))
      ok = moveTree(from + '/' + name, to + '/' + name, conflict) && ok;
    return ok;
  }
  if (conflict == kSkip)
    return true;
  if (conflict == kKeepBoth)
    return QDir().rename(from, freeName(to));
  return !target.isDir() && QFile::remove(to) && QDir().rename(from, to);
}


static QString itemCount(int count)
{
  return QString(count == 1 ? "%1 item" : "%1 items").arg(count);
}


class Item: public QTreeWidgetItem
{
  bool operator<(const QTreeWidgetItem &other) const override
  {
    // folders stay above files in both directions
    const bool dir = data(kName, kDirRole).toBool();
    if (dir != other.data(kName, kDirRole).toBool())
      return dir == (treeWidget()->header()->sortIndicatorOrder() == Qt::AscendingOrder);
    const int column = treeWidget()->sortColumn();
    if (column == kSize || column == kPacked)
      return data(column, kValueRole).toLongLong() < other.data(column, kValueRole).toLongLong();
    return QString::localeAwareCompare(text(column), other.text(column)) < 0;
  }
};


class Window: public QMainWindow
{
  QString _archive;     // what the user opened
  QString _source;      // what snugz reads: for "tar.gz" it is the unpacked tar
  QString _folder;      // the shown folder in the archive, "" or "a/b"
  QString _password;
  bool _passwordIsRight = false;
  bool _readOnly = false;
  QString _dot;         // "./", if snugz needs it in front of the names
  bool _busy = false;
  bool _asking = false;
  QVector<Engine::Entry> _entries;

  struct Opened { QString root, path; QDateTime time; QFile::Permissions permissions; };
  QHash<QString, Opened> _opened;   // files that are open in other programs

  QTreeWidget *_list;
  QLineEdit *_address;
  QStackedWidget *_pages;
  QList<QAction *> _needArchive, _needWrite;
  QAction *_up;

public:
  Window();
  bool openArchive(const QString &path);
  void create(const QStringList &files);

protected:
  void changeEvent(QEvent *event) override;
  void closeEvent(QCloseEvent *event) override;
  void dragEnterEvent(QDragEnterEvent *event) override;
  void dropEvent(QDropEvent *event) override;

private:
  Result run(const QString &title, const QStringList &command, const QStringList &names,
      const QString &password = QString(), const QString &folder = QString(), QByteArray *output = nullptr);
  template <class F> Result withPassword(F f);
  bool hasRightPassword();
  bool list(const QString &file, QVector<Engine::Entry> &entries);
  void showFolder(const QString &folder);
  QStringList selectedPaths() const;
  void activate(QTreeWidgetItem *item);
  void openFile(const QString &path);
  void saveChangedFiles();
  void extract();
  void add(const QStringList &files);
  void remove();
  void test();
  void sizeMenu(const QPoint &point);
  void updateActions();
};


Window::Window()
{
  setAttribute(Qt::WA_DeleteOnClose);
  setAcceptDrops(true);
  resize(QSettings().value("size", QSize(900, 560)).toSize());

  _list = new QTreeWidget;
  _list->setHeaderLabels({ "Name", "Size", "Packed size", "Modified" });
  _list->setRootIsDecorated(false);
  _list->setUniformRowHeights(true);
  _list->setSelectionMode(QAbstractItemView::ExtendedSelection);
  _list->setSortingEnabled(true);
  _list->sortByColumn(kName, Qt::AscendingOrder);
  _list->header()->setStretchLastSection(false);
  _list->header()->setSectionResizeMode(kName, QHeaderView::Stretch);
  _list->setColumnWidth(kModified, 160);
  _list->header()->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(_list->header(), &QWidget::customContextMenuRequested, this, [this](const QPoint &p) { sizeMenu(p); });
  connect(_list, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *item) { activate(item); });
  connect(_list, &QTreeWidget::itemSelectionChanged, this, [this]
  {
    const int count = _list->selectedItems().size();
    statusBar()->showMessage(itemCount(_list->topLevelItemCount())
        + (count > 1 ? QString(", %1 selected").arg(count) : QString()));
  });

  auto *empty = new QLabel("Drop an archive here to open it,\nor drop files to make a new archive.");
  empty->setAlignment(Qt::AlignCenter);
  empty->setEnabled(false);
  _pages = new QStackedWidget;
  _pages->addWidget(empty);
  _pages->addWidget(_list);

  _address = new QLineEdit;
  _address->setReadOnly(true);

  auto *central = new QWidget;
  auto *layout = new QVBoxLayout(central);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);
  layout->addWidget(_address);
  layout->addWidget(_pages);
  setCentralWidget(central);

  const auto action = [this](const QString &text, const char *icon, QStyle::StandardPixmap fallback,
      const QKeySequence &key, auto slot)
  {
    auto *a = new QAction(QIcon::fromTheme(icon, style()->standardIcon(fallback)), text, this);
    a->setShortcut(key);
    connect(a, &QAction::triggered, this, [this, slot] { if (!_busy) slot(); });
    return a;
  };
  QAction *open = action("&Open", "document-open", QStyle::SP_DialogOpenButton, QKeySequence::Open, [this]
  {
    const QString path = QFileDialog::getOpenFileName(this, "Open an archive", QString(),
        "Archives (*.7z *.zip *.rar *.tar *.gz *.tgz *.bz2 *.xz *.zst *.iso *.cab *.001);;All files (*)");
    if (!path.isEmpty())
      openArchive(path);
  });
  QAction *make = action("&New", "document-new", QStyle::SP_FileIcon, QKeySequence::New, [this] { create({}); });
  QAction *unpack = action("&Extract", "archive-extract", QStyle::SP_ArrowDown, QKeySequence("Ctrl+E"), [this] { extract(); });
  QAction *addFiles = action("&Add files", "archive-insert", QStyle::SP_FileDialogNewFolder, QKeySequence("Ctrl+I"), [this]
      { add(QFileDialog::getOpenFileNames(this, "Add files")); });
  QAction *addFolder = action("Add &folder", "folder-new", QStyle::SP_DirIcon, QKeySequence(), [this]
  {
    const QString path = QFileDialog::getExistingDirectory(this, "Add a folder");
    if (!path.isEmpty())
      add({ path });
  });
  QAction *check = action("&Test", "dialog-ok-apply", QStyle::SP_DialogApplyButton, QKeySequence("Ctrl+T"), [this] { test(); });
  QAction *del = action("&Delete", "edit-delete", QStyle::SP_TrashIcon, QKeySequence::Delete, [this] { remove(); });
  _up = action("&Up", "go-up", QStyle::SP_FileDialogToParent, QKeySequence(Qt::Key_Backspace), [this]
      { showFolder(_folder.section('/', 0, -2)); });
  QAction *quit = action("&Quit", "application-exit", QStyle::SP_DialogCloseButton, QKeySequence::Quit, []
      { qApp->closeAllWindows(); });
  QAction *about = action("&About SnugZip", "help-about", QStyle::SP_MessageBoxInformation, QKeySequence(), [this]
  {
    QMessageBox::about(this, "About SnugZip", "<h3>SnugZip " SNUG_VERSION "</h3>"
        "<p>A community fork of 7-Zip. It is not the official 7-Zip.</p>"
        "<p>7-Zip is Copyright (C) 1999-2026 Igor Pavlov.<br>GNU LGPL; the RAR code also has the unRAR restriction.</p>"
        "<p><a href='https://github.com/femboypuppy/SnugZip'>github.com/femboypuppy/SnugZip</a></p>");
  });

  QMenu *file = menuBar()->addMenu("&File");
  file->addActions({ open, make });
  file->addSeparator();
  file->addAction(quit);
  menuBar()->addMenu("&Archive")->addActions({ unpack, addFiles, addFolder, del, check, _up });
  menuBar()->addMenu("&Help")->addAction(about);

  QToolBar *bar = addToolBar("Toolbar");
  bar->setObjectName("toolbar");
  bar->setMovable(false);
  bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  bar->addActions({ _up, open, make });
  bar->addSeparator();
  bar->addActions({ unpack, addFiles, del, check });

  _needArchive = { unpack, check };
  _needWrite = { addFiles, addFolder, del };
  _list->setContextMenuPolicy(Qt::ActionsContextMenu);
  _list->addActions({ unpack, del });
  setWindowTitle("SnugZip");
  statusBar();
  updateActions();
}


void Window::updateActions()
{
  const bool open = !_archive.isEmpty();
  for (QAction *a : _needArchive)
    a->setEnabled(open);
  for (QAction *a : _needWrite)
    a->setEnabled(open && !_readOnly);
  _up->setEnabled(!_folder.isEmpty());
  _address->setVisible(open);
  _pages->setCurrentIndex(open ? 1 : 0);
}


// runs snugz with a progress window that can cancel it
Result Window::run(const QString &title, const QStringList &command, const QStringList &names,
    const QString &password, const QString &folder, QByteArray *output)
{
  if (_busy)
    return Result::Canceled;
  _busy = true;

  QProcess process;
  QByteArray out, errors;
  bool canceled = false;
  QProgressDialog progress(title, "Cancel", 0, 0, this);
  progress.setWindowModality(Qt::WindowModal);
  progress.setMinimumWidth(360);
  progress.setAutoClose(false);
  progress.setAutoReset(false);
  progress.reset(); // or it shows itself
  QEventLoop loop;
  connect(&progress, &QProgressDialog::canceled, &loop, [&] { canceled = true; process.kill(); });
  connect(&process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), &loop, [&] { loop.quit(); });
  connect(&process, &QProcess::errorOccurred, &loop, [&](QProcess::ProcessError e)
      { if (e == QProcess::FailedToStart) loop.quit(); });
  connect(&process, &QProcess::readyReadStandardError, &loop, [&] { errors += process.readAllStandardError(); });
  connect(&process, &QProcess::readyReadStandardOutput, &loop, [&]
  {
    const QByteArray data = process.readAllStandardOutput();
    out += data;
    static const QRegularExpression percent("(\\d+)%");
    auto i = percent.globalMatch(QString::fromLatin1(data));
    int value = -1;
    while (i.hasNext())
      value = i.next().captured(1).toInt();
    if (value >= 0 && command.first() != "l")
    {
      progress.setMaximum(100);
      progress.setValue(value);
    }
  });
  QTimer later;
  later.setSingleShot(true);
  connect(&later, &QTimer::timeout, &progress, &QWidget::show);
  later.start(400);

  QStringList args = command;
  if (command.first() != "l")
    args << "-bsp1";
  Engine::start(process, args, names, password, folder);
  if (process.state() != QProcess::NotRunning)
    loop.exec();
  later.stop();
  progress.disconnect(&loop);
  progress.hide();
  _busy = false;

  out += process.readAllStandardOutput();
  errors += process.readAllStandardError();
  if (output)
    *output = out;
  if (canceled)
    return Result::Canceled;
  if (process.error() != QProcess::FailedToStart && process.exitStatus() == QProcess::NormalExit
      && process.exitCode() <= 1) // 1 is a warning
    return Result::Ok;
  if (errors.contains("Wrong password") || out.contains("Wrong password")
      || (password.isEmpty() && out.contains("Enter password")))
    return Result::NeedPassword;
  QString message = QString::fromUtf8(errors).trimmed();
  if (message.isEmpty())
    message = process.errorString();
  QMessageBox::warning(this, "SnugZip", title + " did not work.\n\n" + message.right(1500));
  return Result::Failed;
}


// calls f again with another password, until it is right or the user gives up
template <class F> Result Window::withPassword(F f)
{
  for (;;)
  {
    const Result result = f();
    if (result != Result::NeedPassword)
      return result;
    bool ok = false;
    const QString password = QInputDialog::getText(this, "Password",
        _password.isEmpty() ? "This archive needs a password:" : "Wrong password. Try again:",
        QLineEdit::Password, QString(), &ok);
    if (!ok || password.isEmpty())
    {
      _password.clear();
      return Result::Canceled;
    }
    _password = password;
  }
}


// before files are written: a wrong password would leave broken files
bool Window::hasRightPassword()
{
  const Engine::Entry *smallest = nullptr;
  for (const Engine::Entry &e : _entries)
    if (e.encrypted && !e.dir && (!smallest || e.size < smallest->size))
      smallest = &e;
  if (!smallest || _passwordIsRight)
    return true;
  const QString path = _dot + smallest->path;
  _passwordIsRight = withPassword([&] { return run("Checking the password", { "t" }, { _source, path }, _password); })
      == Result::Ok;
  return _passwordIsRight;
}


bool Window::list(const QString &file, QVector<Engine::Entry> &entries)
{
  QByteArray output;
  if (withPassword([&] { return run("Opening " + QFileInfo(file).fileName(), { "l", "-slt" }, { file }, _password, QString(), &output); })
      != Result::Ok)
    return false;
  entries = Engine::parseList(output, file);
  return true;
}


bool Window::openArchive(const QString &path)
{
  if (_busy)
    return false;
  saveChangedFiles();
  const QString full = QFileInfo(path).absoluteFilePath();
  const QString oldPassword = _password;
  _password.clear();
  QVector<Engine::Entry> entries;
  if (!list(full, entries))
  {
    _password = oldPassword;
    return false;
  }
  QString source = full;
  bool readOnly = false;
  static const QRegularExpression compressedTar("(\\.tar\\.(gz|bz2|xz|zst)|\\.(tgz|tbz|tbz2|txz|tzst))$",
      QRegularExpression::CaseInsensitiveOption);
  if (compressedTar.match(full).hasMatch() && entries.size() == 1 && !entries[0].dir)
  {
    const QString folder = temporaryFolder();
    if (run("Unpacking " + QFileInfo(full).fileName(), { "x", "-aoa", "-o" + folder }, { full }) != Result::Ok)
      return false;
    const QStringList files = QDir(folder).entryList(QDir::Files | QDir::Hidden);
    if (files.size() == 1)
    {
      source = folder + '/' + files[0];
      readOnly = true;
      if (!list(source, entries))
        return false;
    }
  }
  // shortcut: snugz drops "./" when it writes, so such a tar cannot be changed here
  _dot.clear();
  for (const Engine::Entry &e : std::as_const(entries))
    if (e.dot)
    {
      _dot = "./";
      readOnly = true;
    }
  _archive = full;
  _source = source;
  _readOnly = readOnly;
  _entries = entries;
  _passwordIsRight = false;
  _opened.clear();
  setWindowTitle(QFileInfo(full).fileName() + " - SnugZip");
  showFolder(QString());
  return true;
}


void Window::showFolder(const QString &folder)
{
  _folder = folder;
  const QString prefix = folder.isEmpty() ? QString() : folder + '/';
  QHash<QString, Item *> items;
  const int sizeUnit = QSettings().value("unit/size", kAuto).toInt();
  const int packedUnit = QSettings().value("unit/packed", kAuto).toInt();
  static const QMimeDatabase mimes;
  _list->setSortingEnabled(false);
  _list->clear();
  for (const Engine::Entry &e : _entries)
  {
    if (!e.path.startsWith(prefix))
      continue;
    const QString rest = e.path.mid(prefix.size());
    const QString name = rest.section('/', 0, 0);
    if (name.isEmpty())
      continue;
    const bool below = rest.size() > name.size(); // it is in a subfolder
    Item *&item = items[name];
    if (!item)
    {
      item = new Item;
      item->setText(kName, name);
      item->setData(kName, kPathRole, prefix + name);
      item->setTextAlignment(kSize, Qt::AlignRight | Qt::AlignVCenter);
      item->setTextAlignment(kPacked, Qt::AlignRight | Qt::AlignVCenter);
      _list->addTopLevelItem(item);
    }
    if (below || e.dir)
      item->setData(kName, kDirRole, true);
    if (!below)
      item->setText(kModified, e.modified);
    item->setData(kSize, kValueRole, item->data(kSize, kValueRole).toLongLong() + e.size);
    item->setData(kPacked, kValueRole, item->data(kPacked, kValueRole).toLongLong() + e.packed);
  }
  for (Item *item : std::as_const(items))
  {
    const bool dir = item->data(kName, kDirRole).toBool();
    const QString icon = dir ? "folder" : mimes.mimeTypeForFile(item->text(kName), QMimeDatabase::MatchExtension).iconName();
    item->setIcon(kName, QIcon::fromTheme(icon, style()->standardIcon(dir ? QStyle::SP_DirIcon : QStyle::SP_FileIcon)));
    item->setText(kSize, formatSize(item->data(kSize, kValueRole).toLongLong(), sizeUnit));
    // in a solid archive only the first file of a block has a packed size
    const qint64 packed = item->data(kPacked, kValueRole).toLongLong();
    if (packed || !item->data(kSize, kValueRole).toLongLong())
      item->setText(kPacked, formatSize(packed, packedUnit));
  }
  _list->setSortingEnabled(true);
  _address->setText(QFileInfo(_archive).fileName() + '/' + prefix);
  statusBar()->showMessage(itemCount(items.size()));
  if (_list->topLevelItemCount())
    _list->setCurrentItem(_list->topLevelItem(0));
  updateActions();
  _list->setFocus();
}


// the size units are set for each column, like in the Windows program
void Window::sizeMenu(const QPoint &point)
{
  const int column = _list->header()->logicalIndexAt(point);
  if (column != kSize && column != kPacked)
    return;
  const QString key = column == kSize ? "unit/size" : "unit/packed";
  QMenu menu;
  const int current = QSettings().value(key, kAuto).toInt();
  const char * const names[] = { "Automatic", "Bytes", "KB", "MB", "GB" };
  for (int i = 0; i <= kGB; i++)
  {
    QAction *a = menu.addAction(names[i]);
    a->setCheckable(true);
    a->setChecked(i == current);
    a->setData(i);
  }
  if (const QAction *chosen = menu.exec(_list->header()->mapToGlobal(point)))
  {
    QSettings().setValue(key, chosen->data());
    showFolder(_folder);
  }
}


QStringList Window::selectedPaths() const
{
  QStringList paths;
  for (const QTreeWidgetItem *item : _list->selectedItems())
    paths << item->data(kName, kPathRole).toString();
  return paths;
}


void Window::activate(QTreeWidgetItem *item)
{
  if (_busy)
    return;
  const QString path = item->data(kName, kPathRole).toString();
  if (item->data(kName, kDirRole).toBool())
    showFolder(path);
  else
    openFile(path);
}


void Window::openFile(const QString &path)
{
  // ".." in a name could point to a file of the user, which would then be opened and packed
  if (!Engine::isSafePath(path) || path.endsWith(".desktop", Qt::CaseInsensitive))
  {
    QMessageBox::information(this, "SnugZip", "SnugZip does not open this file directly. Extract it first.");
    return;
  }
  if (!hasRightPassword())
    return;
  const QString root = temporaryFolder();
  if (run("Opening " + path.section('/', -1), { "x", "-aoa", "-o" + root }, { _source, _dot + path }, _password) != Result::Ok)
    return;
  const QString file = root + '/' + path;
  const QFileInfo info(file);
  if (!info.isFile() || info.isSymLink() || !info.canonicalFilePath().startsWith(QFileInfo(root).canonicalFilePath() + '/'))
  {
    QMessageBox::information(this, "SnugZip", "This item is a link. Extract it first.");
    return;
  }
  // a program from an archive must not start by a double click
  const QFile::Permissions permissions = QFile::permissions(file);
  QFile::setPermissions(file, permissions & ~(QFile::ExeOwner | QFile::ExeUser | QFile::ExeGroup | QFile::ExeOther));
  if (!_readOnly)
    _opened.insert(file, { root, path, QFileInfo(file).lastModified(), permissions });
  if (isArchiveName(file))
  {
    auto *window = new Window;
    window->show();
    window->openArchive(file);
  }
  else if (!QDesktopServices::openUrl(QUrl::fromLocalFile(file)))
    QMessageBox::warning(this, "SnugZip", "No program could open this file.");
}


// asks to put files back into the archive, if another program has saved them
void Window::saveChangedFiles()
{
  if (_busy || _asking)
    return;
  _asking = true;
  for (const QString &file : _opened.keys())
  {
    Opened &o = _opened[file];
    const QDateTime time = QFileInfo(file).lastModified();
    if (!time.isValid() || time == o.time)
      continue;
    o.time = time;
    if (QMessageBox::question(this, "SnugZip",
          QString("\"%1\" was changed.\nPut the new version into the archive?").arg(o.path)) != QMessageBox::Yes)
      continue;
    const QFile::Permissions current = QFile::permissions(file);
    QFile::setPermissions(file, o.permissions);
    const Result result = run("Saving " + o.path, { "a" }, { _source, o.path }, _password, o.root);
    QFile::setPermissions(file, current);
    if (result == Result::Ok)
      list(_source, _entries);
    else
      QMessageBox::warning(this, "SnugZip", "The archive was not changed. Copy your new version before you close SnugZip:\n" + file);
  }
  _asking = false;
}


void Window::changeEvent(QEvent *event)
{
  QMainWindow::changeEvent(event);
  // later: a dialog must not open inside this event
  if (event->type() == QEvent::ActivationChange && isActiveWindow() && !_opened.isEmpty())
    QTimer::singleShot(0, this, [this] { saveChangedFiles(); });
}


void Window::closeEvent(QCloseEvent *event)
{
  if (_busy)
  {
    event->ignore();
    return;
  }
  saveChangedFiles();
  QSettings().setValue("size", size());
  event->accept();
}


void Window::extract()
{
  QStringList selected = selectedPaths();
  const QFileInfo info(_archive);
  QDialog dialog(this);
  dialog.setWindowTitle("Extract");
  dialog.setMinimumWidth(480);
  auto *form = new QFormLayout(&dialog);
  // not the temporary folder, which is deleted on exit
  const bool temporary = info.absolutePath().startsWith(temporaryRoot().path());
  auto *destination = new QLineEdit(temporary ? QDir::homePath() : info.absolutePath());
  auto *browse = new QPushButton("Browse…");
  auto *row = new QHBoxLayout;
  row->addWidget(destination);
  row->addWidget(browse);
  connect(browse, &QPushButton::clicked, &dialog, [&]
  {
    const QString path = QFileDialog::getExistingDirectory(&dialog, "Extract to", destination->text());
    if (!path.isEmpty())
      destination->setText(path);
  });
  form->addRow("Extract to:", row);
  QString name = info.completeBaseName().remove(QRegularExpression("\\.tar$"));
  if (name.isEmpty() || name == info.fileName())
    name = info.fileName() + " files";
  auto *subfolder = new QCheckBox(QString("Into a new folder \"%1\"").arg(name));
  subfolder->setChecked(true);
  form->addRow(subfolder);
  QCheckBox *only = nullptr;
  if (selected.size() > 1 || (selected.size() == 1 && _list->topLevelItemCount() > 1))
  {
    only = new QCheckBox(QString("Only the selected items (%1)").arg(selected.size()));
    only->setChecked(selected.size() > 1);
    form->addRow(only);
  }
  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText("Extract");
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  form->addRow(buttons);
  if (dialog.exec() != QDialog::Accepted || destination->text().isEmpty())
    return;
  if (!only || !only->isChecked())
    selected.clear();

  const QString target = QDir(destination->text()).absoluteFilePath(subfolder->isChecked() ? name : ".");
  if (!hasRightPassword())
    return;
  if (!QDir().mkpath(target))
  {
    QMessageBox::warning(this, "SnugZip", "Cannot make the folder " + target);
    return;
  }

  // selected items go into the target without the folders above them
  const QString prefix = selected.isEmpty() || _folder.isEmpty() ? QString() : _folder + '/';
  bool conflicts = false;
  for (const Engine::Entry &e : _entries)
    if (!e.dir && e.path.startsWith(prefix) && Engine::isSafePath(e.path)
        && (selected.isEmpty() || selected.contains(prefix + e.path.mid(prefix.size()).section('/', 0, 0)))
        && QFileInfo::exists(target + '/' + e.path.mid(prefix.size())))
      conflicts = true;
  Conflict conflict = kReplace;
  if (conflicts)
  {
    QMessageBox box(QMessageBox::Question, "SnugZip", "Some of these files are in the folder already.",
        QMessageBox::Cancel, this);
    const QAbstractButton *replace = box.addButton("Replace", QMessageBox::AcceptRole);
    const QAbstractButton *skip = box.addButton("Skip", QMessageBox::AcceptRole);
    const QAbstractButton *both = box.addButton("Keep both", QMessageBox::AcceptRole);
    box.exec();
    if (box.clickedButton() == skip)
      conflict = kSkip;
    else if (box.clickedButton() == both)
      conflict = kKeepBoth;
    else if (box.clickedButton() != replace)
      return;
  }
  const char * const switches[] = { "-aoa", "-aos", "-aou" };

  QScopedPointer<QTemporaryDir> stage;
  if (!prefix.isEmpty())
  {
    // in the target, so that the files only have to be renamed
    stage.reset(new QTemporaryDir(target + "/.snugzip-XXXXXX"));
    if (!stage->isValid())
      return;
  }
  QStringList names = { _source };
  for (const QString &path : std::as_const(selected))
    names << _dot + path;
  const Result result = run("Extracting " + info.fileName(),
      { "x", switches[conflict], "-o" + (stage ? stage->path() : target) }, names, _password);
  if (result != Result::Ok)
    return;
  if (stage)
    for (const QString &path : std::as_const(selected))
    {
      const QString from = stage->filePath(path);
      if ((QFileInfo::exists(from) || QFileInfo(from).isSymLink())
          && !moveTree(from, target + '/' + path.section('/', -1), conflict))
        QMessageBox::warning(this, "SnugZip", "Cannot write " + path.section('/', -1));
    }
  statusBar()->showMessage("Extracted to " + target);
}


void Window::create(const QStringList &files)
{
  QDialog dialog(this);
  dialog.setWindowTitle("New archive");
  dialog.setMinimumWidth(520);
  auto *form = new QFormLayout(&dialog);

  auto *items = new QListWidget;
  items->addItems(files);
  auto *addFiles = new QPushButton("Add files…");
  auto *addFolder = new QPushButton("Add folder…");
  auto *row = new QHBoxLayout;
  row->addWidget(addFiles);
  row->addWidget(addFolder);
  row->addStretch();
  form->addRow(items);
  form->addRow(row);
  auto *archive = new QLineEdit;
  auto *browse = new QPushButton("Browse…");
  auto *archiveRow = new QHBoxLayout;
  archiveRow->addWidget(archive);
  archiveRow->addWidget(browse);
  form->addRow("Archive:", archiveRow);
  auto *format = new QComboBox;
  format->addItems({ "7z", "zip", "tar" });
  form->addRow("Format:", format);
  auto *level = new QComboBox;
  level->addItem("Store (no compression)", "-mx0");
  level->addItem("Fast", "-mx3");
  level->addItem("Normal", "-mx5");
  level->addItem("Maximum", "-mx9");
  level->setCurrentIndex(2);
  form->addRow("Compression:", level);
  auto *password = new QLineEdit;
  password->setEchoMode(QLineEdit::Password);
  form->addRow("Password:", password);
  auto *show = new QCheckBox("Show password");
  auto *hideNames = new QCheckBox("Also hide the file names");
  form->addRow(show);
  form->addRow(hideNames);
  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText("Create");
  form->addRow(buttons);

  const auto update = [&]
  {
    // the name follows the first item, until the user writes another one
    if (!archive->isModified() && items->count())
    {
      const QFileInfo first(items->item(0)->text());
      const QString base = items->count() == 1 ? (first.isDir() ? first.fileName() : first.completeBaseName()) : first.dir().dirName();
      archive->setText(first.absolutePath() + '/' + (base.isEmpty() ? "archive" : base) + '.' + format->currentText());
    }
    hideNames->setEnabled(format->currentText() == "7z" && !password->text().isEmpty());
    password->setEnabled(format->currentText() != "tar");
    buttons->button(QDialogButtonBox::Ok)->setEnabled(items->count() && !archive->text().isEmpty());
  };
  connect(addFiles, &QPushButton::clicked, &dialog, [&] { items->addItems(QFileDialog::getOpenFileNames(&dialog, "Add files")); update(); });
  connect(addFolder, &QPushButton::clicked, &dialog, [&]
  {
    const QString path = QFileDialog::getExistingDirectory(&dialog, "Add a folder");
    if (!path.isEmpty())
      items->addItem(path);
    update();
  });
  connect(browse, &QPushButton::clicked, &dialog, [&]
  {
    const QString path = QFileDialog::getSaveFileName(&dialog, "New archive", archive->text());
    if (!path.isEmpty())
    {
      archive->setText(path);
      archive->setModified(true);
    }
    update();
  });
  connect(format, &QComboBox::currentTextChanged, &dialog, [&](const QString &type)
  {
    QString path = archive->text();
    path.replace(QRegularExpression("\\.(7z|zip|tar)$"), '.' + type);
    const bool typed = archive->isModified();
    archive->setText(path);
    archive->setModified(typed);
    update();
  });
  connect(password, &QLineEdit::textChanged, &dialog, update);
  connect(archive, &QLineEdit::textChanged, &dialog, update);
  connect(show, &QCheckBox::toggled, &dialog, [&](bool on) { password->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password); });
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  update();
  if (dialog.exec() != QDialog::Accepted)
    return;

  const QString path = QDir::current().absoluteFilePath(archive->text());
  QStringList names = { path };
  for (int i = 0; i < items->count(); i++)
    names << QFileInfo(items->item(i)->text()).absoluteFilePath();
  if (QFileInfo::exists(path))
  {
    // "a" would add to the old archive
    if (names.mid(1).contains(path)
        || QMessageBox::question(this, "SnugZip", QFileInfo(path).fileName() + " is there already. Replace it?") != QMessageBox::Yes)
      return;
  }
  const QString type = format->currentText();
  const QString secret = type == "tar" ? QString() : password->text();
  QStringList command = { "a", "-t" + type };
  if (type != "tar")
    command << level->currentData().toString();
  if (!secret.isEmpty() && type == "7z" && hideNames->isChecked())
    command << "-mhe=on";
  if (!secret.isEmpty() && type == "zip")
    command << "-mem=AES256";
  // the new archive is made next to the old one, which stays until the new one is complete
  const QString part = freeName(path + ".part");
  names[0] = part;
  if (run("Creating " + QFileInfo(path).fileName(), command, names, secret) != Result::Ok)
  {
    QFile::remove(part);
    return;
  }
  // std::rename replaces the old archive in one step
  if (std::rename(QFile::encodeName(part), QFile::encodeName(path)) != 0)
  {
    QMessageBox::warning(this, "SnugZip", "Cannot write " + path);
    return;
  }
  if (openArchive(path))
    statusBar()->showMessage("Created " + path);
}


void Window::add(const QStringList &files)
{
  if (files.isEmpty() || _readOnly || !hasRightPassword())
    return;
  QStringList names = { _source };
  QTemporaryDir stage;
  QString folder;
  if (_folder.isEmpty())
    for (const QString &file : files)
      names << QFileInfo(file).absoluteFilePath();
  else
  {
    // links with the paths of the archive: snugz follows them
    folder = stage.path();
    if (!Engine::isSafePath(_folder) || !QDir(folder).mkpath(_folder))
      return;
    for (const QString &file : files)
    {
      const QString name = _folder + '/' + QFileInfo(file).fileName();
      if (!QFile::link(QFileInfo(file).absoluteFilePath(), folder + '/' + name))
        continue;
      names << name;
    }
  }
  if (run("Adding to " + QFileInfo(_archive).fileName(), { "a" }, names, _password, folder) != Result::Ok)
    return;
  if (list(_source, _entries))
    showFolder(_folder);
}


void Window::remove()
{
  const QStringList selected = selectedPaths();
  if (selected.isEmpty() || _readOnly || !hasRightPassword())
    return;
  if (QMessageBox::question(this, "SnugZip", QString("Delete %1 from the archive? This cannot be undone.")
        .arg(selected.size() == 1 ? '"' + selected[0].section('/', -1) + '"' : itemCount(selected.size())))
      != QMessageBox::Yes)
    return;
  if (run("Deleting", { "d" }, QStringList{ _source } + selected, _password) != Result::Ok)
    return;
  if (list(_source, _entries))
    showFolder(_folder);
}


void Window::test()
{
  if (!hasRightPassword())
    return;
  if (run("Testing " + QFileInfo(_archive).fileName(), { "t" }, { _source }, _password) == Result::Ok)
    QMessageBox::information(this, "SnugZip", "The archive is OK.");
}


void Window::dragEnterEvent(QDragEnterEvent *event)
{
  if (event->mimeData()->hasUrls() && !event->source())
    event->acceptProposedAction();
}


void Window::dropEvent(QDropEvent *event)
{
  QStringList files;
  for (const QUrl &url : event->mimeData()->urls())
    if (url.isLocalFile())
      files << url.toLocalFile();
  if (files.isEmpty() || _busy)
    return;
  event->acceptProposedAction();
  // later: the program that gave the files must not wait for the dialogs
  QTimer::singleShot(0, this, [this, files]
  {
    if (_archive.isEmpty())
    {
      if (files.size() == 1 && QFileInfo(files[0]).isFile() && isArchiveName(files[0]))
        openArchive(files[0]);
      else
        create(files);
    }
    else if (!_readOnly && QMessageBox::question(this, "SnugZip",
          "Add " + itemCount(files.size()) + " to this archive?") == QMessageBox::Yes)
      add(files);
  });
}


int main(int argc, char **argv)
{
  QApplication app(argc, argv);
  app.setApplicationName("SnugZip");
  app.setOrganizationName("SnugZip");
  app.setDesktopFileName("snugzip");
  app.setWindowIcon(QIcon::fromTheme("snugzip", QIcon(app.applicationDirPath() + "/snugzip.png")));

  const QStringList args = app.arguments().mid(1);
  auto *window = new Window;
  window->show();
  if (args.size() == 1 && !QFileInfo(args[0]).isDir())
    window->openArchive(args[0]);
  else if (!args.isEmpty())
    window->create(args);
  return app.exec();
}
