// Test of CPP/7zip/UI/SnugZipQt/Engine.cpp with a real snugz. usage: SNUGZ=path/to/snugz ./engine_test

#include "Engine.h"
#include "Lang.h"
#include "Safety.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAILED at line %d: %s\n%s\n", __LINE__, #x, g_log.constData()); exit(1); } } while (false)

static QByteArray g_log;

static QByteArray run(const QStringList &command, const QStringList &names, const QString &password = QString(),
    const QString &folder = QString(), bool mustWork = true)
{
  QProcess p;
  Engine::start(p, command, names, password, folder);
  p.waitForFinished(60000);
  const QByteArray out = p.readAllStandardOutput();
  g_log = out + p.readAllStandardError();
  CHECK(mustWork == (p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0));
  return out;
}

static void write(const QString &path, const QByteArray &data)
{
  QFile f(path);
  CHECK(f.open(QIODevice::WriteOnly));
  f.write(data);
}

static QByteArray read(const QString &path)
{
  QFile f(path);
  CHECK(f.open(QIODevice::ReadOnly));
  return f.readAll();
}

static QStringList paths(const QString &archive, const QString &password = QString())
{
  QStringList r;
  for (const Engine::Entry &e : Engine::parseList(run({ "l", "-slt" }, { archive }, password), archive))
    r << (e.dir ? e.path + '/' : e.path);
  r.sort();
  return r;
}

int main(int argc, char **argv)
{
  QCoreApplication app(argc, argv);
  QTemporaryDir tmp;
  const QString root = tmp.path();
  CHECK(QDir(root).mkpath("in/sub"));
  // names that must stay names: a switch, a list file, a wildcard, other letters
  const QStringList names = { "-oops", "@list", "a*b", "é 猫.txt" };
  for (const QString &n : names)
    write(root + "/in/" + n, n.toUtf8());
  write(root + "/in/sub/deep.txt", "deep");

  for (const QString type : { "7z", "zip", "tar" })
  {
    const QString a = root + "/a." + type;
    run({ "a" }, QStringList{ a } + names + QStringList{ "sub" }, QString(), root + "/in");
    CHECK(paths(a) == QStringList({ "-oops", "@list", "a*b", "sub/", "sub/deep.txt", "é 猫.txt" }));

    const QString out = root + "/out-" + type;
    run({ "x", "-o" + out }, { a, "a*b", "sub" });
    CHECK(QDir(out).entryList(QDir::AllEntries | QDir::NoDotAndDotDot, QDir::Name) == QStringList({ "a*b", "sub" }));
    CHECK(read(out + "/sub/deep.txt") == "deep");

    // a changed file goes back to the same place
    write(out + "/sub/deep.txt", "changed, and longer");
    run({ "a" }, { a, "sub/deep.txt" }, QString(), out);
    CHECK(run({ "e", "-so" }, { a, "sub/deep.txt" }) == "changed, and longer");

    run({ "d" }, { a, "sub" });
    CHECK(paths(a) == QStringList({ "-oops", "@list", "a*b", "é 猫.txt" }));
  }

  // a folder is added at a place in the archive through a link, as the window does it
  CHECK(QDir(root).mkpath("stage/top") && QFile::link(root + "/in/sub", root + "/stage/top/sub"));
  run({ "a" }, { root + "/linked.7z", "top/sub" }, QString(), root + "/stage");
  CHECK(run({ "e", "-so" }, { root + "/linked.7z", "top/sub/deep.txt" }) == "deep");

  // names that start with "./" are shown without it
  const QVector<Engine::Entry> dotted = Engine::parseList("\n----------\nPath = .\nFolder = +\n\nPath = ./a\nSize = 1\n\n", "x.tar");
  CHECK(dotted.size() == 1 && dotted[0].path == "a" && dotted[0].dot);

  // a password, also for the names
  const QString secret = root + "/secret.7z";
  run({ "a", "-mhe=on" }, { secret, "sub" }, "pass word é", root + "/in");
  const QByteArray asked = run({ "l", "-slt" }, { secret }, QString(), QString(), false);
  CHECK(asked.contains("Enter password"));
  run({ "t" }, { secret }, "wrong", QString(), false);
  CHECK(g_log.contains("Wrong password"));
  run({ "t" }, { secret }, "pass word é");
  // new data gets the same password
  run({ "a", "-mhe=on" }, { secret, "é 猫.txt" }, "pass word é", root + "/in");
  CHECK(paths(secret, "pass word é") == QStringList({ "sub/", "sub/deep.txt", "é 猫.txt" }));
  run({ "l" }, { secret }, QString(), QString(), false);
  for (const Engine::Entry &e : Engine::parseList(run({ "l", "-slt" }, { secret }, "pass word é"), secret))
    CHECK(e.dir || e.encrypted);

  CHECK(Engine::isSafePath("a/b c"));
  for (const QString bad : { "", "/etc/passwd", "..", "a/../../b", "a//b", "./a" })
    CHECK(!Engine::isSafePath(bad));

  // the words of 7-Zip. A text that it does not have stays in English
  Lang::load(qEnvironmentVariable("LANG_FILES"), { "de-AT" });
  CHECK(Lang::text("&Open") == QString::fromUtf8("Ö&ffnen"));
  CHECK(Lang::text("Packed size") == QString::fromUtf8("Gepackte Größe"));
  CHECK(Lang::text("Add") == QString::fromUtf8("Hinzufügen"));
  CHECK(Lang::text("Format:", "Archive &format:").endsWith(':') && !Lang::text("Format:", "Archive &format:").contains('&'));
  CHECK(Lang::text("Open &recent") == "Open &recent");
  // a word that only SnugZip has
  CHECK(Lang::text("&More options", "More options") == QString::fromUtf8("Mehr Optionen"));
  CHECK(Lang::text("%1 found").arg(3) == "3 gefunden");
  CHECK(Safety::isDisguisedName("a/photo.JPG.exe") && Safety::isDisguisedName("a.pdf   .sh"));
  CHECK(!Safety::isDisguisedName("setup.exe") && !Safety::isDisguisedName("a.tar.gz") && !Safety::isDisguisedName("x.jpg.d/run.sh"));
  CHECK(Safety::isDisguisedName(QString("ann") + QChar(0x202E) + "gpj.exe"));
  CHECK(Safety::isHuge(qint64(2) << 30, 1000) && !Safety::isHuge(qint64(2) << 30, 1 << 30) && !Safety::isHuge(100000, 1));
  CHECK(Safety::passwordStrength("abc") == 0 && Safety::passwordStrength("aaaaaaaaaaaaaaaa") == 0);
  CHECK(Safety::passwordStrength("Password123456") == 0);
  const QString suggested = Safety::suggestPassword();
  CHECK(suggested.size() == 16 && Safety::passwordStrength(suggested) == 3 && suggested != Safety::suggestPassword());
  Lang::load(qEnvironmentVariable("LANG_FILES"), { "en-US" });
  CHECK(Lang::text("&Open") == "&Open");

  puts("ok engine");
  return 0;
}
