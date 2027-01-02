// main.cpp : the window of SnugZip for Linux. All work on archives is done by snugz (Engine.h)
// shortcut: only the words that 7-Zip has translations for (Lang.h) follow the language, the other texts are English

#include "Engine.h"
#include "Lang.h"
#include "Safety.h"
#include "Preview.h"
#include "../SnugZip/Version.h"

#include <QActionGroup>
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
#include <QDrag>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLibraryInfo>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QMimeDatabase>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QShortcut>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStyle>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolBar>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QTranslator>
#include <QUrl>
#include <QVBoxLayout>

#include <cstdio>
#include <functional>

enum class Result { Ok, Failed, NeedPassword, Canceled };
enum Column { kName, kSize, kPacked, kModified };
enum Unit { kAuto, kBytes, kKB, kMB, kGB };
enum Conflict { kReplace, kSkip, kKeepBoth };

using Lang::text;

static const int kValueRole = Qt::UserRole;       // what a column is sorted by
static const int kDirRole = Qt::UserRole + 1;
static const int kPathRole = Qt::UserRole + 2;    // the path in the archive
static const int kEntryRole = Qt::UserRole + 3;   // the number in the list of a file

// one for all windows: a window can show an archive that another one extracted
static QTemporaryDir &temporaryRoot()
{
  // in a Flatpak other programs do not see /tmp, but they see the cache folder
  static const QString base = []
  {
    if (!qEnvironmentVariableIsSet("FLATPAK_ID"))
      return QDir::tempPath();
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QDir().mkpath(cache);
    return cache;
  }();
  static QTemporaryDir dir(base + "/SnugZip-XXXXXX");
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


// the name of a new folder for the files of an archive
static QString folderName(const QFileInfo &archive)
{
  QString name = archive.completeBaseName().remove(QRegularExpression("\\.tar$"));
  if (name.isEmpty() || name == archive.fileName())
    name = archive.fileName() + " files";
  return name;
}


// the list of files. A drag does not take its rows, but the files of the archive
class Tree: public QTreeWidget
{
public:
  std::function<void()> drag;
private:
  void startDrag(Qt::DropActions) override { drag(); }
};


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


// where new files go: into this folder, or next to this file
static QString folderOf(const QTreeWidgetItem *item)
{
  if (!item)
    return QString();
  if (!item->data(kName, kDirRole).toBool())
    item = item->parent();
  return item ? item->data(kName, kPathRole).toString() : QString();
}


class Window: public QMainWindow
{
  QString _archive;     // what the user opened
  QString _source;      // what snugz reads: for "tar.gz" it is the unpacked tar
  QString _password;
  bool _passwordIsRight = false;
  bool _readOnly = false;
  QString _dot;         // "./", if snugz needs it in front of the names
  bool _busy = false;
  bool _asking = false;
  int _count = 0;       // the files and folders in the archive
  QVector<Engine::Entry> _entries;
  QStringList _dragged;   // what is unpacked for a drag already
  QString _dragRoot;      // and where

  struct Opened { QString root, path; QDateTime time; QFile::Permissions permissions; };
  QHash<QString, Opened> _opened;   // files that are open in other programs

  Tree *_list;
  QStackedWidget *_pages;
  QSplitter *_split;
  Preview *_preview;
  QTimer _previewLater;
  QList<QAction *> _needArchive, _needWrite;
  QLineEdit *_search;
  QSet<QString> _openBeforeSearch;

public:
  Window();
  bool openArchive(const QString &path);
  void create(const QStringList &files);
  void extract();
  bool extractHere();
  void checkForNewVersion();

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
  void fillTree();
  void updatePreview();
  QTreeWidgetItem *currentSelection() const;
  QStringList selectedPaths() const;
  void activate(QTreeWidgetItem *item);
  void openFile(const QString &path);
  void saveChangedFiles();
  void dragOut();
  void add(const QStringList &files, const QString &folder);
  void remove();
  void test();
  bool isSafeToExtract(const QStringList &selected, const QString &folder);
  void sizeMenu(const QPoint &point);
  void updateActions();
  void search(const QString &text);
  void colorMenu(QMenu *view);
  void showNewVersion(unsigned version);
};


Window::Window()
{
  setAttribute(Qt::WA_DeleteOnClose);
  setAcceptDrops(true);
  // size, place and "maximized". "size" is from older versions
  if (!restoreGeometry(QSettings().value("geometry").toByteArray()))
    resize(QSettings().value("size", QSize(1050, 620)).toSize());

  _list = new Tree;
  _list->drag = [this] { dragOut(); };
  _list->setDragDropMode(QAbstractItemView::DragOnly);
  _list->setHeaderLabels({ text("Name"), text("Size"), text("Packed size"), text("Modified") });
  _list->setExpandsOnDoubleClick(false); // activate() does it, also for the Enter key
  _list->setUniformRowHeights(true);
  _list->setSelectionMode(QAbstractItemView::ExtendedSelection);
  _list->setSortingEnabled(true);
  _list->sortByColumn(kName, Qt::AscendingOrder);
  _list->header()->setStretchLastSection(false);
  _list->header()->setSectionResizeMode(kName, QHeaderView::Stretch);
  // widths and order of the columns as they were left
  const QByteArray columns = QSettings().value("columns").toByteArray();
  for (const int column : { kSize, kPacked, kModified })
    _list->header()->setSectionResizeMode(column, QHeaderView::Interactive);
  _list->header()->resizeSection(kSize, 100);
  _list->header()->resizeSection(kPacked, 120);
  _list->header()->resizeSection(kModified, 150);
  if (_list->header()->restoreState(columns))
    _list->sortByColumn(_list->header()->sortIndicatorSection(), _list->header()->sortIndicatorOrder());
  _list->header()->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(_list->header(), &QWidget::customContextMenuRequested, this, [this](const QPoint &p) { sizeMenu(p); });
  connect(_list, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *item) { activate(item); });
  _previewLater.setSingleShot(true);
  _previewLater.setInterval(150); // not for every file while an arrow key is held
  connect(&_previewLater, &QTimer::timeout, this, [this] { updatePreview(); });
  connect(_list, &QTreeWidget::itemSelectionChanged, this, [this]
  {
    const int count = _list->selectedItems().size();
    statusBar()->showMessage(itemCount(_count) + (count > 1 ? QString(", %1 selected").arg(count) : QString()));
    _previewLater.start();
  });

  auto *empty = new QLabel("Drop an archive here to open it,\nor drop files to make a new archive.");
  empty->setAlignment(Qt::AlignCenter);
  empty->setEnabled(false);
  _preview = new Preview;
  _split = new QSplitter;
  _split->addWidget(_list);
  _split->addWidget(_preview);
  _split->setStretchFactor(0, 1);
  _split->setCollapsible(0, false);
  _split->setSizes({ 740, 310 });
  _split->restoreState(QSettings().value("split").toByteArray());
  _pages = new QStackedWidget;
  _pages->addWidget(empty);
  _pages->addWidget(_split);
  setCentralWidget(_pages);

  const auto action = [this](const QString &label, const char *icon, QStyle::StandardPixmap fallback,
      const QKeySequence &key, auto slot)
  {
    auto *a = new QAction(QIcon::fromTheme(icon, style()->standardIcon(fallback)), label, this);
    a->setShortcut(key);
    connect(a, &QAction::triggered, this, [this, slot] { if (!_busy) slot(); });
    return a;
  };
  QAction *open = action(text("&Open"), "document-open", QStyle::SP_DialogOpenButton, QKeySequence::Open, [this]
  {
    const QString path = QFileDialog::getOpenFileName(this, "Open an archive", QString(),
        "Archives (*.7z *.zip *.rar *.tar *.gz *.tgz *.bz2 *.xz *.zst *.iso *.cab *.001);;All files (*)");
    if (!path.isEmpty())
      openArchive(path);
  });
  QAction *make = action("&New", "document-new", QStyle::SP_FileIcon, QKeySequence::New, [this] { create({}); });
  QAction *unpack = action(text("&Extract", "Extract"), "archive-extract", QStyle::SP_ArrowDown, QKeySequence("Ctrl+E"), [this] { extract(); });
  QAction *addFiles = action(text("&Add files", "Add"), "archive-insert", QStyle::SP_FileDialogNewFolder, QKeySequence("Ctrl+I"), [this]
  {
    const QString folder = folderOf(currentSelection());
    add(QFileDialog::getOpenFileNames(this, folder.isEmpty() ? "Add files" : "Add files to " + folder), folder);
  });
  QAction *addFolder = action("Add &folder", "folder-new", QStyle::SP_DirIcon, QKeySequence(), [this]
  {
    const QString folder = folderOf(currentSelection());
    const QString path = QFileDialog::getExistingDirectory(this, folder.isEmpty() ? "Add a folder" : "Add a folder to " + folder);
    if (!path.isEmpty())
      add({ path }, folder);
  });
  QAction *check = action(text("&Test", "Test"), "dialog-ok-apply", QStyle::SP_DialogApplyButton, QKeySequence("Ctrl+T"), [this] { test(); });
  QAction *del = action(text("&Delete"), "edit-delete", QStyle::SP_TrashIcon, QKeySequence::Delete, [this] { remove(); });
  QAction *quit = action(text("&Quit", "E&xit"), "application-exit", QStyle::SP_DialogCloseButton, QKeySequence::Quit, []
      { qApp->closeAllWindows(); });
  QAction *about = action(text("&About SnugZip", "&About SnugZip..."), "help-about", QStyle::SP_MessageBoxInformation, QKeySequence(), [this]
  {
    QMessageBox::about(this, "About SnugZip", "<h3>SnugZip " SNUG_VERSION "</h3>"
        "<p>A community fork of 7-Zip. It is not the official 7-Zip.</p>"
        "<p>7-Zip is Copyright (C) 1999-2026 Igor Pavlov.<br>GNU LGPL; the RAR code also has the unRAR restriction.</p>"
        "<p><a href='https://github.com/femboypuppy/SnugZip'>github.com/femboypuppy/SnugZip</a></p>");
  });

  QMenu *file = menuBar()->addMenu(text("&File"));
  file->addActions({ open, make });
  QMenu *recent = file->addMenu("Open &recent");
  connect(recent, &QMenu::aboutToShow, this, [this, recent]
  {
    recent->clear();
    const QStringList paths = QSettings().value("recent").toStringList();
    for (const QString &path : paths)
      if (QFileInfo::exists(path))
        connect(recent->addAction(QString(path).replace('&', "&&")), &QAction::triggered, this,
            [this, path] { if (!_busy) openArchive(path); });
    if (recent->isEmpty())
      recent->addAction("Nothing yet")->setEnabled(false);
    else
    {
      recent->addSeparator();
      connect(recent->addAction("&Clear the list"), &QAction::triggered, this, [] { QSettings().remove("recent"); });
    }
  });
  file->addSeparator();
  file->addAction(quit);
  menuBar()->addMenu("&Archive")->addActions({ unpack, addFiles, addFolder, del, check });
  QMenu *view = menuBar()->addMenu(text("&View"));
  QAction *sidebar = view->addAction("&Sidebar with preview");
  sidebar->setShortcut(Qt::Key_F9);
  sidebar->setCheckable(true);
  sidebar->setChecked(QSettings().value("sidebar", true).toBool());
  _preview->setVisible(sidebar->isChecked());
  connect(sidebar, &QAction::toggled, this, [this](bool on)
  {
    QSettings().setValue("sidebar", on);
    _preview->setVisible(on);
    updatePreview();
  });
  colorMenu(view);
  QMenu *help = menuBar()->addMenu(text("&Help"));
  QAction *updates = help->addAction("Tell me about &new versions");
  updates->setCheckable(true);
  updates->setChecked(QSettings().value("updates/check", true).toBool());
  connect(updates, &QAction::toggled, this, [](bool on) { QSettings().setValue("updates/check", on); });
  help->addAction(about);

  QToolBar *bar = addToolBar("Toolbar");
  bar->setObjectName("toolbar");
  bar->setMovable(false);
  bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  bar->addActions({ open, make });
  bar->addSeparator();
  bar->addActions({ unpack, addFiles, del, check });
  auto *space = new QWidget;
  space->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  bar->addWidget(space);
  _search = new QLineEdit;
  _search->setPlaceholderText(text("Search in the archive") + " (Ctrl+F)");
  _search->setAccessibleName(text("Search in the archive"));
  _search->setClearButtonEnabled(true);
  _search->setMaximumWidth(260);
  bar->addWidget(_search);
  connect(_search, &QLineEdit::textChanged, this, [this](const QString &words) { search(words); });
  connect(_search, &QLineEdit::returnPressed, this, [this] { _list->setFocus(); });
  auto *find = new QShortcut(QKeySequence::Find, this);
  connect(find, &QShortcut::activated, this, [this] { _search->setFocus(); _search->selectAll(); });
  auto *leave = new QShortcut(Qt::Key_Escape, _search, nullptr, nullptr, Qt::WidgetShortcut);
  connect(leave, &QShortcut::activated, this, [this] { _search->clear(); _list->setFocus(); });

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
  _pages->setCurrentIndex(open ? 1 : 0);
  _search->setEnabled(open);
}


// shows the items with these words in their name, and the folders that they are in
static int filterTree(QTreeWidgetItem *item, const QString &words, bool inside)
{
  const bool match = !words.isEmpty() && item->text(kName).contains(words, Qt::CaseInsensitive);
  int found = match ? 1 : 0;
  for (int i = 0; i < item->childCount(); i++)
    found += filterTree(item->child(i), words, inside || match);
  const bool shown = words.isEmpty() || inside || found;
  item->setHidden(!shown);
  // a hidden item must not be deleted or extracted with the selection
  if (!shown)
    item->setSelected(false);
  if (!words.isEmpty() && found > (match ? 1 : 0))
    item->setExpanded(true);
  return found;
}


void Window::search(const QString &words)
{
  int found = 0;
  for (int i = 0; i < _list->topLevelItemCount(); i++)
    found += filterTree(_list->topLevelItem(i), words, false);
  statusBar()->showMessage(words.isEmpty() ? itemCount(_count) : text("%1 found").arg(found));
}


static const struct { const char *name; QRgb color; } kAccents[] =
{
  { "Blue", 0x2d7dd2 }, { "Green", 0x2e8b57 }, { "Orange", 0xd9730d },
  { "Purple", 0x8250df }, { "Red", 0xd1344b }, { "Pink", 0xc73e8a }
};

// the colors of the system, changed by the two settings
static void applyColors()
{
  static const QPalette system = QApplication::palette();
  QPalette p = system;
  const QSettings settings;
  if (settings.value("colors/black", false).toBool())
  {
    const QColor black(0, 0, 0), near(0x14, 0x14, 0x14), light(0xe8, 0xe8, 0xe8), dim(0x77, 0x77, 0x77);
    for (const auto role : { QPalette::Window, QPalette::Base })
      p.setColor(role, black);
    for (const auto role : { QPalette::AlternateBase, QPalette::Button, QPalette::ToolTipBase })
      p.setColor(role, near);
    for (const auto role : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText, QPalette::BrightText })
    {
      p.setColor(role, light);
      p.setColor(QPalette::Disabled, role, dim);
    }
    p.setColor(QPalette::Light, QColor(0x33, 0x33, 0x33));
    p.setColor(QPalette::Mid, QColor(0x22, 0x22, 0x22));
    p.setColor(QPalette::Dark, black);
    p.setColor(QPalette::PlaceholderText, dim);
    p.setColor(QPalette::Link, QColor(0x6c, 0xb4, 0xff));
  }
  const int accent = settings.value("colors/accent", 0).toInt(); // 0: the color of the system
  if (accent > 0 && accent <= int(std::size(kAccents)))
  {
    p.setColor(QPalette::Highlight, QColor(kAccents[accent - 1].color));
    p.setColor(QPalette::HighlightedText, Qt::white);
  }
  QApplication::setPalette(p);
  // on black, a field has no visible edge: it is a bit lighter
  if (settings.value("colors/black", false).toBool())
    p.setColor(QPalette::Base, QColor(0x24, 0x24, 0x24));
  QApplication::setPalette(p, "QLineEdit");
  QApplication::setPalette(p, "QListWidget");
}


void Window::colorMenu(QMenu *view)
{
  QMenu *menu = view->addMenu(text("&Accent color", "Accent color"));
  auto *group = new QActionGroup(menu);
  for (int i = 0; i <= int(std::size(kAccents)); i++)
  {
    QAction *a = menu->addAction(text(i ? kAccents[i - 1].name : "Color of the system"));
    a->setCheckable(true);
    group->addAction(a);
    connect(a, &QAction::triggered, this, [i] { QSettings().setValue("colors/accent", i); applyColors(); });
  }
  connect(menu, &QMenu::aboutToShow, this, [group]
      { group->actions().value(QSettings().value("colors/accent", 0).toInt(), group->actions()[0])->setChecked(true); });
  QAction *black = view->addAction(text("Pure &black background", "Pure black background"));
  black->setCheckable(true);
  black->setChecked(QSettings().value("colors/black", false).toBool());
  connect(black, &QAction::toggled, this, [](bool on) { QSettings().setValue("colors/black", on); applyColors(); });
}


// a button in the status bar. It only opens the download page: SnugZip installs nothing by itself
void Window::showNewVersion(unsigned version)
{
  if (version <= NSnug::kThisVersion)
    return;
  auto *button = new QPushButton(QString("SnugZip %1.%2.%3 is out. &Download")
      .arg(version >> 16).arg((version >> 8) & 0xFF).arg(version & 0xFF));
  button->setFlat(true);
  connect(button, &QPushButton::clicked, this, [] { QDesktopServices::openUrl(QUrl(SNUG_LATEST_URL)); });
  statusBar()->addPermanentWidget(button);
}


// asks GitHub at most once a day, and keeps the answer for the other starts
void Window::checkForNewVersion()
{
  QSettings settings;
  if (!settings.value("updates/check", true).toBool())
    return;
  if (settings.value("updates/day").toString() == QDate::currentDate().toString(Qt::ISODate))
  {
    showNewVersion(settings.value("updates/version").toUInt());
    return;
  }
  settings.setValue("updates/day", QDate::currentDate().toString(Qt::ISODate));
  auto *network = new QNetworkAccessManager(this);
  // the tests use a server on this computer
  QNetworkRequest request(QUrl(qEnvironmentVariable("SNUGZIP_UPDATE_URL", SNUG_LATEST_URL)));
  request.setHeader(QNetworkRequest::UserAgentHeader, "SnugZip");
  request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
  request.setTransferTimeout(10000);
  QNetworkReply *reply = network->head(request);
  connect(reply, &QNetworkReply::finished, this, [this, network, reply]
  {
    // the address that GitHub forwards to has the version
    const unsigned version = NSnug::VersionFromUrl(reply->header(QNetworkRequest::LocationHeader).toUrl().toEncoded().constData());
    if (version)
      QSettings().setValue("updates/version", version);
    showNewVersion(version);
    network->deleteLater();
  });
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
  QProgressDialog progress(title, text("Cancel"), 0, 0, this);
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
    const QString password = QInputDialog::getText(this, text("Password"),
        _password.isEmpty() ? text("This archive needs a password:", "Enter password:") : "Wrong password. Try again:",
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
  // not an archive that was inside another one: it is deleted on exit
  if (!full.startsWith(temporaryRoot().path()))
  {
    QStringList recent = QSettings().value("recent").toStringList();
    recent.removeAll(full);
    recent.prepend(full);
    QSettings().setValue("recent", QStringList(recent.mid(0, 10)));
  }
  _archive = full;
  _source = source;
  _readOnly = readOnly;
  _entries = entries;
  // only an archive with hidden names has asked already, and so this password is right
  _passwordIsRight = !_password.isEmpty();
  _opened.clear();
  setWindowTitle(QFileInfo(full).fileName() + " - SnugZip");
  _preview->clear();
  _list->clear(); // nothing stays open from the old archive
  _search->clear();
  fillTree();
  _list->setFocus();
  return true;
}


// all folders of the archive as a tree. Open folders and the selection stay
// shortcut: all items are made at once, make the children on demand if huge archives are slow
void Window::fillTree()
{
  QSet<QString> open, selected;
  for (QTreeWidgetItemIterator i(_list); *i; ++i)
  {
    const QString path = (*i)->data(kName, kPathRole).toString();
    if ((*i)->isExpanded())
      open.insert(path);
    if ((*i)->isSelected())
      selected.insert(path);
  }

  QHash<QString, Item *> items;
  _dragged.clear(); // the archive can have other files now
  _list->setSortingEnabled(false);
  _list->clear();
  for (int number = 0; number < _entries.size(); number++)
  {
    const Engine::Entry &e = _entries[number];
    Item *parent = nullptr;
    for (int start = 0, end = 0; start < e.path.size(); start = end + 1)
    {
      end = e.path.indexOf('/', start);
      if (end < 0)
        end = e.path.size();
      if (end == start)
        continue;
      const QString path = e.path.left(end);
      Item *&item = items[path];
      if (!item)
      {
        item = new Item;
        item->setText(kName, e.path.mid(start, end - start));
        item->setData(kName, kPathRole, path);
        item->setTextAlignment(kSize, Qt::AlignRight | Qt::AlignVCenter);
        item->setTextAlignment(kPacked, Qt::AlignRight | Qt::AlignVCenter);
        if (parent)
          parent->addChild(item);
        else
          _list->addTopLevelItem(item);
      }
      const bool last = end == e.path.size();
      if (!last || e.dir)
        item->setData(kName, kDirRole, true);
      else
        item->setData(kName, kEntryRole, number);
      if (last)
        item->setText(kModified, e.modified);
      item->setData(kSize, kValueRole, item->data(kSize, kValueRole).toLongLong() + e.size);
      item->setData(kPacked, kValueRole, item->data(kPacked, kValueRole).toLongLong() + e.packed);
      parent = item;
    }
  }

  const int sizeUnit = QSettings().value("unit/size", kAuto).toInt();
  const int packedUnit = QSettings().value("unit/packed", kAuto).toInt();
  static const QMimeDatabase mimes;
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

  for (auto i = items.cbegin(); i != items.cend(); ++i)
  {
    if (open.contains(i.key()))
      i.value()->setExpanded(true);
    if (selected.contains(i.key()))
      i.value()->setSelected(true);
  }
  // for the keyboard, but not selected: "add files" would go there
  if (selected.isEmpty() && _list->topLevelItemCount())
    _list->setCurrentItem(_list->topLevelItem(0), kName, QItemSelectionModel::NoUpdate);
  _count = items.size();
  statusBar()->showMessage(itemCount(_count));
  if (!_search->text().isEmpty())
    search(_search->text());
  updateActions();
  _previewLater.start();
}


// the sidebar follows the selection
void Window::updatePreview()
{
  if (_archive.isEmpty() || _preview->isHidden())
  {
    _preview->clear();
    return;
  }
  const QList<QTreeWidgetItem *> selected = _list->selectedItems();
  if (selected.size() != 1)
  {
    _preview->clear();
    const QString name = QFileInfo(_archive).fileName();
    _preview->describe(QIcon::fromTheme("package-x-generic", style()->standardIcon(QStyle::SP_FileIcon)),
        selected.isEmpty() ? name : itemCount(selected.size()) + " selected",
        selected.isEmpty() ? formatSize(QFileInfo(_archive).size(), kAuto) : QString());
    return;
  }
  const QTreeWidgetItem *item = selected.first();
  const QString size = item->text(kSize);
  if (item->data(kName, kDirRole).toBool())
  {
    _preview->clear();
    _preview->describe(item->icon(kName), item->text(kName), "Folder, " + itemCount(item->childCount()) + "\n" + size);
    return;
  }
  const Engine::Entry &e = _entries[item->data(kName, kEntryRole).toInt()];
  const QMimeType type = QMimeDatabase().mimeTypeForFile(item->text(kName), QMimeDatabase::MatchExtension);
  if (e.encrypted && !_passwordIsRight)
    _preview->showLocked([this] { if (!_busy && hasRightPassword()) updatePreview(); });
  else
    _preview->showFile(_source, _dot + e.path, _password, e.size);
  _preview->describe(item->icon(kName), item->text(kName), type.comment() + "\n" + size + "\n" + e.modified);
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
    fillTree();
  }
}


QTreeWidgetItem *Window::currentSelection() const
{
  const QList<QTreeWidgetItem *> selected = _list->selectedItems();
  return selected.size() == 1 ? selected.first() : nullptr;
}


// the selected items, without those that are inside a selected folder
QStringList Window::selectedPaths() const
{
  QStringList paths;
  for (const QTreeWidgetItem *item : _list->selectedItems())
  {
    bool inside = false;
    for (const QTreeWidgetItem *up = item->parent(); up; up = up->parent())
      inside = inside || up->isSelected();
    if (!inside)
      paths << item->data(kName, kPathRole).toString();
  }
  return paths;
}


void Window::activate(QTreeWidgetItem *item)
{
  if (_busy)
    return;
  if (item->data(kName, kDirRole).toBool())
    item->setExpanded(!item->isExpanded());
  else
    openFile(item->data(kName, kPathRole).toString());
}


void Window::openFile(const QString &path)
{
  // ".." in a name could point to a file of the user, which would then be opened and packed
  if (!Engine::isSafePath(path) || path.endsWith(".desktop", Qt::CaseInsensitive))
  {
    QMessageBox::information(this, "SnugZip", "SnugZip does not open this file directly. Extract it first.");
    return;
  }
  if (Safety::isDisguisedName(path) && !isSafeToExtract({ path }, temporaryRoot().path()))
    return;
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


// the selected items are unpacked first, and the other program copies them from the temporary folder
void Window::dragOut()
{
  if (_busy)
    return;
  QStringList selected = selectedPaths();
  selected.removeIf([](const QString &path) { return !Engine::isSafePath(path); });
  if (selected.isEmpty())
    return;
  if (selected != _dragged)
  {
    // a question takes the mouse away, and then the user drags again
    if (!isSafeToExtract(selected, temporaryRoot().path()) || !hasRightPassword())
      return;
    const QString root = temporaryFolder();
    QStringList names = { _source };
    for (const QString &path : std::as_const(selected))
      names << _dot + path;
    if (run("Unpacking", { "x", "-aoa", "-o" + root }, names, _password) != Result::Ok)
      return;
    _dragged = selected;
    _dragRoot = root;
  }
  // shortcut: a drag can only carry files that exist, so after a long unpack or a password the user drags again
  if (!(QGuiApplication::mouseButtons() & Qt::LeftButton))
  {
    statusBar()->showMessage("Unpacked. Drag the items again.");
    return;
  }
  QList<QUrl> urls;
  for (const QString &path : std::as_const(selected))
    urls << QUrl::fromLocalFile(_dragRoot + '/' + path);
  auto *data = new QMimeData;
  data->setUrls(urls);
  auto *drag = new QDrag(this);
  drag->setMimeData(data);
  if (const QTreeWidgetItem *item = _list->currentItem())
    drag->setPixmap(item->icon(kName).pixmap(32, 32));
  // only a copy: the archive does not change
  drag->exec(Qt::CopyAction);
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
    {
      if (list(_source, _entries))
        fillTree();
    }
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
  _preview->clear(); // stops sound, and deletes its temporary files
  QSettings().setValue("geometry", saveGeometry());
  QSettings().setValue("columns", _list->header()->saveState());
  QSettings().setValue("split", _split->saveState());
  event->accept();
}


// asks about a huge archive, too little space, and programs that look like documents
bool Window::isSafeToExtract(const QStringList &selected, const QString &folder)
{
  qint64 size = 0;
  QStringList disguised;
  for (const Engine::Entry &e : std::as_const(_entries))
  {
    bool wanted = selected.isEmpty();
    for (const QString &s : selected)
      wanted = wanted || e.path == s || e.path.startsWith(s + '/');
    if (!wanted || e.dir)
      continue;
    size += e.size;
    if (disguised.size() < 5 && Safety::isDisguisedName(e.path))
      disguised << QString(e.path).replace(QChar(0x202E), "[RLO]");
  }
  const auto ask = [this](const QString &question)
  {
    // not QMessageBox: with the theme of Plasma, Enter did not press the button that was set for it
    QDialog box(this);
    box.setWindowTitle("SnugZip");
    auto *icon = new QLabel;
    icon->setPixmap(box.style()->standardIcon(QStyle::SP_MessageBoxWarning).pixmap(48, 48));
    auto *label = new QLabel(question + "\n\n" + text("Extract it anyway?"));
    label->setTextFormat(Qt::PlainText); // the names come from the archive
    label->setWordWrap(true);
    label->setMinimumWidth(360);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Yes | QDialogButtonBox::No);
    buttons->button(QDialogButtonBox::Yes)->setAutoDefault(false); // Enter never means "Yes"
    buttons->button(QDialogButtonBox::No)->setDefault(true);
    connect(buttons, &QDialogButtonBox::clicked, &box, [&box, buttons](QAbstractButton *button)
    {
      box.done(buttons->standardButton(button) == QDialogButtonBox::Yes ? QDialog::Accepted : QDialog::Rejected);
    });
    auto *row = new QHBoxLayout;
    row->addWidget(icon, 0, Qt::AlignTop);
    row->addWidget(label, 1);
    auto *layout = new QVBoxLayout(&box);
    layout->addLayout(row);
    layout->addWidget(buttons);
    buttons->button(QDialogButtonBox::No)->setFocus();
    return box.exec() == QDialog::Accepted;
  };
  // the folder may not be there yet
  QFileInfo there(folder);
  while (!there.exists() && !there.isRoot())
    there.setFile(there.absolutePath());
  const qint64 free = QStorageInfo(there.absoluteFilePath()).bytesAvailable();
  const bool full = free >= 0 && size > free;
  if ((full || Safety::isHuge(size, QFileInfo(_archive).size()))
      && !ask(text(full ? "There is not enough free space for this." : "This archive unpacks to much more than its size.")
          + "\n" + QLocale().formattedDataSize(size)))
    return false;
  return disguised.isEmpty()
      || ask(text("These are programs, but they are named like documents:") + "\n\n" + disguised.join('\n'));
}


void Window::extract()
{
  QStringList selected = selectedPaths();
  const QFileInfo info(_archive);
  QDialog dialog(this);
  dialog.setWindowTitle(text("Extract"));
  dialog.setMinimumWidth(480);
  auto *form = new QFormLayout(&dialog);
  // not the temporary folder, which is deleted on exit
  const bool temporary = info.absolutePath().startsWith(temporaryRoot().path());
  const QString usual = temporary ? QDir::homePath() : info.absolutePath();
  // a folder that the user chose last time instead of the usual one
  const QString last = QSettings().value("extract/folder").toString();
  auto *destination = new QLineEdit(QFileInfo(last).isDir() ? last : usual);
  auto *browse = new QPushButton(text("Browse…", "Browse"));
  auto *row = new QHBoxLayout;
  row->addWidget(destination);
  row->addWidget(browse);
  connect(browse, &QPushButton::clicked, &dialog, [&]
  {
    const QString path = QFileDialog::getExistingDirectory(&dialog, "Extract to", destination->text());
    if (!path.isEmpty())
      destination->setText(path);
  });
  form->addRow(text("Extract to:", "E&xtract to:"), row);
  const QString name = folderName(info);
  auto *subfolder = new QCheckBox(QString("Into a new folder \"%1\"").arg(name));
  subfolder->setChecked(QSettings().value("extract/subfolder", true).toBool());
  form->addRow(subfolder);
  QCheckBox *only = nullptr;
  if (!selected.isEmpty())
  {
    only = new QCheckBox(QString("Only the selected items (%1)").arg(selected.size()));
    only->setChecked(true);
    form->addRow(only);
  }
  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText(text("Extract"));
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  form->addRow(buttons);
  if (dialog.exec() != QDialog::Accepted || destination->text().isEmpty())
    return;
  if (!only || !only->isChecked())
    selected.clear();
  QSettings().setValue("extract/subfolder", subfolder->isChecked());
  if (QDir::cleanPath(destination->text()) != usual)
    QSettings().setValue("extract/folder", QDir::cleanPath(destination->text()));
  else
    QSettings().remove("extract/folder");

  const QString target = QDir(destination->text()).absoluteFilePath(subfolder->isChecked() ? name : ".");
  if (!isSafeToExtract(selected, target) || !hasRightPassword())
    return;
  if (!QDir().mkpath(target))
  {
    QMessageBox::warning(this, "SnugZip", "Cannot make the folder " + target);
    return;
  }

  // selected items go into the target without the folders that all of them are in
  QString prefix;
  if (!selected.isEmpty())
  {
    QString common = selected.first().section('/', 0, -2);
    for (const QString &path : std::as_const(selected))
      while (!common.isEmpty() && !path.startsWith(common + '/'))
        common = common.section('/', 0, -2);
    if (!common.isEmpty())
      prefix = common + '/';
  }
  const auto wanted = [&](const QString &path)
  {
    for (const QString &s : std::as_const(selected))
      if (path == s || path.startsWith(s + '/'))
        return true;
    return selected.isEmpty();
  };
  bool conflicts = false;
  for (const Engine::Entry &e : _entries)
    if (!e.dir && wanted(e.path) && Engine::isSafePath(e.path)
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
      // ".." would move a file of the user that is outside of the temporary folder
      const QString from = stage->filePath(path), to = target + '/' + path.mid(prefix.size());
      if (Engine::isSafePath(path) && (QFileInfo::exists(from) || QFileInfo(from).isSymLink())
          && (!QDir().mkpath(QFileInfo(to).path()) || !moveTree(from, to, conflict)))
        QMessageBox::warning(this, "SnugZip", "Cannot write " + to);
    }
  statusBar()->showMessage("Extracted to " + target);
}


// into a new folder next to the archive. An archive with one file or folder needs no new folder
bool Window::extractHere()
{
  const QFileInfo info(_archive);
  if (!isSafeToExtract({}, info.absolutePath()) || !hasRightPassword())
    return false;
  QTemporaryDir stage(info.absolutePath() + "/.snugzip-XXXXXX");
  if (!stage.isValid())
  {
    QMessageBox::warning(this, "SnugZip", "Cannot write into " + info.absolutePath());
    return false;
  }
  if (run("Extracting " + info.fileName(), { "x", "-aoa", "-o" + stage.path() }, { _source }, _password) != Result::Ok)
    return false;
  const QStringList made = QDir(stage.path()).entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
  QString target = info.absolutePath();
  if (made.size() != 1)
  {
    target = freeName(target + '/' + folderName(info));
    if (!QDir().mkdir(target))
    {
      QMessageBox::warning(this, "SnugZip", "Cannot make the folder " + target);
      return false;
    }
  }
  for (const QString &name : made)
  {
    const QString to = made.size() == 1 ? freeName(target + '/' + name) : target + '/' + name;
    if (!QDir().rename(stage.filePath(name), to))
    {
      QMessageBox::warning(this, "SnugZip", "Cannot write " + to);
      return false;
    }
  }
  return true;
}


void Window::create(const QStringList &files)
{
  QDialog dialog(this);
  dialog.setWindowTitle(text("New archive", "Add to archive"));
  dialog.setMinimumWidth(520);
  auto *form = new QFormLayout(&dialog);

  auto *items = new QListWidget;
  items->addItems(files);
  auto *addFiles = new QPushButton(text("Add files…", "Add"));
  auto *addFolder = new QPushButton("Add folder…");
  auto *row = new QHBoxLayout;
  row->addWidget(addFiles);
  row->addWidget(addFolder);
  row->addStretch();
  form->addRow(items);
  form->addRow(row);
  auto *archive = new QLineEdit;
  auto *browse = new QPushButton(text("Browse…", "Browse"));
  auto *archiveRow = new QHBoxLayout;
  archiveRow->addWidget(archive);
  archiveRow->addWidget(browse);
  // a row with two widgets needs its own label, or the "&" is shown
  auto *archiveLabel = new QLabel(text("&Archive:"));
  archiveLabel->setBuddy(archive);
  form->addRow(archiveLabel, archiveRow);
  auto *format = new QComboBox;
  format->addItems({ "7z", "zip", "tar", "tar.gz", "tar.xz", "tar.bz2" });
  form->addRow(text("&Format:", "Archive &format:"), format);
  auto *password = new QLineEdit;
  password->setEchoMode(QLineEdit::Password);
  form->addRow(text("&Password:", "Password"), password);
  auto *show = new QCheckBox(text("Show password", "&Show password"));
  auto *strength = new QLabel;
  auto *suggest = new QPushButton(text("Suggest"));
  suggest->setAutoDefault(false);
  auto *showRow = new QHBoxLayout;
  showRow->addWidget(show);
  showRow->addWidget(strength, 1, Qt::AlignRight);
  showRow->addWidget(suggest);
  form->addRow(showRow);
  // what most people do not need to change is behind a button
  auto *more = new QPushButton(text("&More options", "More options"));
  more->setCheckable(true);
  more->setAutoDefault(false);
  form->addRow(more);
  auto *expert = new QWidget;
  auto *expertForm = new QFormLayout(expert);
  expertForm->setContentsMargins(0, 0, 0, 0);
  auto *level = new QComboBox;
  level->addItem(text("Store (no compression)", "Store"), "-mx0");
  level->addItem(text("Fast"), "-mx3");
  level->addItem(text("Normal"), "-mx5");
  level->addItem(text("Maximum"), "-mx9");
  level->setCurrentIndex(std::clamp(QSettings().value("new/level", 2).toInt(), 0, 3));
  expertForm->addRow(text("&Compression:", "Compression &level:"), level);
  auto *hideNames = new QCheckBox(text("Also hide the file names", "Encrypt file &names"));
  hideNames->setChecked(QSettings().value("new/hideNames", false).toBool());
  expertForm->addRow(hideNames);
  form->addRow(expert);
  expert->hide();
  auto *verify = new QCheckBox(text("Check the archive afterwards"));
  verify->setChecked(QSettings().value("new/check", false).toBool());
  form->addRow(verify);
  connect(more, &QPushButton::toggled, &dialog, [&](bool on) { expert->setVisible(on); dialog.adjustSize(); });
  format->setCurrentText(QSettings().value("new/format", "7z").toString());
  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Ok)->setText("Create");
  const QString lastFolder = QSettings().value("new/folder").toString();
  QString usual;  // the folder of the first item
  form->addRow(buttons);

  const auto update = [&]
  {
    // the name follows the first item, until the user writes another one
    if (!archive->isModified() && items->count())
    {
      const QFileInfo first(items->item(0)->text());
      const QString base = items->count() == 1 ? (first.isDir() ? first.fileName() : first.completeBaseName()) : first.dir().dirName();
      usual = first.absolutePath();
      const QString folder = QFileInfo(lastFolder).isDir() ? lastFolder : usual;
      archive->setText(folder + '/' + (base.isEmpty() ? "archive" : base) + '.' + format->currentText());
    }
    hideNames->setEnabled(format->currentText() == "7z" && !password->text().isEmpty());
    const QString type = format->currentText();
    password->setEnabled(!type.startsWith("tar"));
    suggest->setEnabled(password->isEnabled());
    static const char * const words[] = { "Weak", "Fair", "Good", "Strong" };
    strength->setText(password->text().isEmpty() || !password->isEnabled()
        ? QString() : text(words[Safety::passwordStrength(password->text())]));
    level->setEnabled(type != "tar");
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
    path.replace(QRegularExpression("\\.(7z|zip|tar(\\.(gz|xz|bz2))?)$"), '.' + type);
    const bool typed = archive->isModified();
    archive->setText(path);
    archive->setModified(typed);
    update();
  });
  connect(password, &QLineEdit::textChanged, &dialog, update);
  connect(suggest, &QPushButton::clicked, &dialog, [&]
  {
    show->setChecked(true); // it has to be seen, to be written down
    password->setText(Safety::suggestPassword());
  });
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
  QSettings settings;
  settings.setValue("new/format", type);
  settings.setValue("new/level", level->currentIndex());
  settings.setValue("new/hideNames", hideNames->isChecked());
  settings.setValue("new/check", verify->isChecked());
  const QString folder = QFileInfo(path).absolutePath();
  if (folder != usual)
    settings.setValue("new/folder", folder);
  else
    settings.remove("new/folder");
  const QString secret = type.startsWith("tar") ? QString() : password->text();
  // "tar.gz" is a tar file that is compressed in a second step
  const QString packer = type == "tar.gz" ? "gzip" : type == "tar.xz" ? "xz" : type == "tar.bz2" ? "bzip2" : QString();
  QStringList command = { "a", "-t" + (packer.isEmpty() ? type : "tar") };
  if (!type.startsWith("tar"))
    command << level->currentData().toString();
  if (!secret.isEmpty() && type == "7z" && hideNames->isChecked())
    command << "-mhe=on";
  if (!secret.isEmpty() && type == "zip")
    command << "-mem=AES256";
  // the new archive is made next to the old one, which stays until the new one is complete
  const QString part = freeName(path + ".part");
  const QString title = "Creating " + QFileInfo(path).fileName();
  Result result = Result::Failed;
  if (packer.isEmpty())
  {
    names[0] = part;
    result = run(title, command, names, secret);
  }
  else
  {
    // next to the archive: /tmp is often in memory, and too small for this
    // shortcut: if the archive goes into a folder that is being packed, this empty folder is packed too
    QTemporaryDir stage(QFileInfo(path).absolutePath() + "/.snugzip-XXXXXX");
    QString inner = QFileInfo(path).completeBaseName();
    if (!inner.endsWith(".tar"))
      inner += ".tar";
    names[0] = stage.filePath(inner);
    if (stage.isValid())
      result = run(title, command, names);
    else
      QMessageBox::warning(this, "SnugZip", "Cannot write " + path);
    if (result == Result::Ok)
      result = run("Compressing " + inner, { "a", "-t" + packer, level->currentData().toString() }, { part, names[0] });
  }
  if (result != Result::Ok)
  {
    QFile::remove(part);
    return;
  }
  // before it replaces an old archive
  if (verify->isChecked() && run("Testing " + QFileInfo(path).fileName(), { "t" }, { part }, secret) != Result::Ok)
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


void Window::add(const QStringList &files, const QString &into)
{
  if (files.isEmpty() || _readOnly || !hasRightPassword())
    return;
  QStringList names = { _source };
  QTemporaryDir stage;
  QString folder;
  if (into.isEmpty())
    for (const QString &file : files)
      names << QFileInfo(file).absoluteFilePath();
  else
  {
    // links with the paths of the archive: snugz follows them
    folder = stage.path();
    if (!Engine::isSafePath(into) || !QDir(folder).mkpath(into))
      return;
    for (const QString &file : files)
    {
      const QString name = into + '/' + QFileInfo(file).fileName();
      if (!QFile::link(QFileInfo(file).absoluteFilePath(), folder + '/' + name))
        continue;
      names << name;
    }
  }
  if (run("Adding to " + QFileInfo(_archive).fileName(), { "a" }, names, _password, folder) != Result::Ok)
    return;
  if (list(_source, _entries))
    fillTree();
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
    fillTree();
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
  // a drop on a folder of the tree adds into it
  const QPoint point = _list->viewport()->mapFromGlobal(mapToGlobal(event->position().toPoint()));
  const QString folder = _list->isVisible() && _list->viewport()->rect().contains(point) ?
      folderOf(_list->itemAt(point)) : QString();
  // later: the program that gave the files must not wait for the dialogs
  QTimer::singleShot(0, this, [this, files, folder]
  {
    if (_archive.isEmpty())
    {
      if (files.size() == 1 && QFileInfo(files[0]).isFile() && isArchiveName(files[0]))
        openArchive(files[0]);
      else
        create(files);
    }
    else if (!_readOnly && QMessageBox::question(this, "SnugZip",
          "Add " + itemCount(files.size()) + (folder.isEmpty() ? QString(" to this archive?") : " to \"" + folder + "\"?"))
          == QMessageBox::Yes)
      add(files, folder);
  });
}


int main(int argc, char **argv)
{
  QApplication app(argc, argv);
  app.setApplicationName("SnugZip");
  app.setOrganizationName("SnugZip");
  const QString id = qEnvironmentVariable("FLATPAK_ID", "snugzip");
  app.setDesktopFileName(id);
  app.setWindowIcon(QIcon::fromTheme(id, QIcon(app.applicationDirPath() + "/snugzip.png")));
  // next to the program in the .tar.gz, in "share" in the packages
  QString words = app.applicationDirPath() + "/Lang"; // SnugLang is next to it
  if (!QFileInfo(words).isDir())
    words = app.applicationDirPath() + "/../share/snugzip/Lang";
  Lang::load(words, QLocale::system().uiLanguages());
  QTranslator qtWords; // the buttons and the file dialogs of Qt
  if (qtWords.load(QLocale(), "qtbase", "_", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
    app.installTranslator(&qtWords);
  applyColors();

  const QStringList args = app.arguments().mid(1);
  // the entries in the menu of the file manager use these three
  const QString mode = args.value(0);
  if (mode == "--extract-here")
  {
    app.setQuitOnLastWindowClosed(false); // there is no window, only questions
    bool ok = true;
    for (const QString &archive : args.mid(1))
    {
      Window window;
      ok = window.openArchive(archive) && window.extractHere() && ok;
    }
    return ok ? 0 : 1;
  }
  auto *window = new Window;
  window->show();
  window->checkForNewVersion();
  if (mode == "--extract")
  {
    if (window->openArchive(args.value(1)))
      window->extract();
  }
  else if (mode == "--add")
    window->create(args.mid(1));
  else if (args.size() == 1 && !QFileInfo(args[0]).isDir())
    window->openArchive(args[0]);
  else if (!args.isEmpty())
    window->create(args);
  return app.exec();
}
