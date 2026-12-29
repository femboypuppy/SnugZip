// Engine.cpp

#include "Engine.h"

#include <QCoreApplication>
#include <QFileInfo>

namespace Engine {

QString program()
{
  const QString custom = qEnvironmentVariable("SNUGZ");
  return custom.isEmpty() ? QCoreApplication::applicationDirPath() + "/snugz" : custom;
}

void start(QProcess &process, const QStringList &command, const QStringList &names,
    const QString &password, const QString &folder)
{
  // -spd: "*" and "?" in file names are not wildcards
  QStringList args = command;
  args << "-sccUTF-8" << "-spd";
  if (!password.isEmpty() && (command.first() == "a" || command.first() == "u" || command.first() == "d"))
    args << "-p"; // asks for the password of the new data
  args << "--" << names;
  if (!folder.isEmpty())
    process.setWorkingDirectory(folder);
  process.start(program(), args);
  // it can ask to open the archive, then for the new data, and then to repeat it
  if (!password.isEmpty())
    process.write((password + "\n").repeated(3).toUtf8());
  process.closeWriteChannel();
}

QVector<Entry> parseList(const QByteArray &output, const QString &archive)
{
  QVector<Entry> entries;
  const QString text = QString::fromUtf8(output);
  const int start = text.indexOf("\n----------\n");
  if (start < 0)
    return entries;
  // shortcut: a file name with a new line in it is shown cut, use the library of 7-Zip when that matters
  const QStringList blocks = text.mid(start + 12).split("\n\n", Qt::SkipEmptyParts);
  for (const QString &block : blocks)
  {
    Entry e;
    bool isItem = false;
    for (const QString &line : block.split('\n'))
    {
      const int eq = line.indexOf(" = ");
      if (eq < 0)
        continue;
      const QString key = line.left(eq);
      const QString value = line.mid(eq + 3);
      if (key == "Path") e.path = value;
      else if (key == "Size") { e.size = value.toLongLong(); isItem = true; }
      else if (key == "Packed Size") { e.packed = value.toLongLong(); isItem = true; }
      else if (key == "Modified") e.modified = value.left(16);
      else if (key == "Folder" && value == "+") { e.dir = true; isItem = true; }
      else if (key == "Attributes" && value.startsWith('D')) e.dir = true;
      else if (key == "Encrypted") e.encrypted = (value == "+");
    }
    if (e.path.isEmpty())
    {
      if (!isItem)
        continue;
      e.path = QFileInfo(archive).completeBaseName(); // xz and bzip2 store no name
    }
    // "tar -C folder ." makes names like "./a"
    if (e.path == ".")
      continue;
    if (e.path.startsWith("./"))
    {
      e.dot = true;
      e.path.remove(0, 2);
    }
    entries.append(e);
  }
  return entries;
}

bool isSafePath(const QString &path)
{
  if (path.isEmpty() || path.startsWith('/'))
    return false;
  const QStringList parts = path.split('/');
  return !parts.contains("..") && !parts.contains(".") && !parts.contains(QString());
}

}
