// Lang.cpp

#include "Lang.h"

#include <QFile>
#include <QHash>
#include <QRegularExpression>

namespace Lang {

static QHash<QString, QString> g_Words; // plain English text -> translation

// a line with a number sets the ID of the next text, and an empty line skips an ID
static QHash<int, QString> read(const QString &path)
{
  QHash<int, QString> texts;
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly))
    return texts;
  int id = -1;
  for (QString line : QString::fromUtf8(file.readAll()).split('\n'))
  {
    line.remove('\r');
    if (line.startsWith(QChar(0xFEFF)))
      line.remove(0, 1);
    if (line.startsWith(';'))
      continue;
    bool number = false;
    const int value = line.toInt(&number);
    if (number)
    {
      id = value;
      continue;
    }
    if (id >= 0 && !line.isEmpty())
      texts.insert(id, line);
    if (id >= 0)
      id++;
  }
  return texts;
}

// without "&", "...", ":" and the "(&O)" of Asian languages
static QString plain(QString s)
{
  static const QRegularExpression extras("\\s*\\(&\\w\\)|&|(\\.\\.\\.|…|[:：])$");
  return s.remove(extras).trimmed();
}

void load(const QString &folder, const QStringList &languages)
{
  g_Words.clear();
  QString chosen;
  const QHash<int, QString> english = read(folder + "/en.ttt");
  QHash<int, QString> other;
  for (QString language : languages)
  {
    language = language.toLower().replace('_', '-');
    // "zh-Hant-TW" is "zh-tw", and Chinese without a country is simplified
    if (language.startsWith("zh"))
      language = language.contains("hant") || language.endsWith("tw") || language.endsWith("hk") ? "zh-tw" : "zh-cn";
    if (language.startsWith("en") || language == "c")
      return;
    other = read(folder + '/' + language + ".txt");
    if (other.isEmpty())
      other = read(folder + '/' + language.section('-', 0, 0) + ".txt");
    if (!other.isEmpty())
    {
      chosen = language;
      break;
    }
  }
  // the words that only SnugZip has, as lines "English=translation". They go first
  QFile own(folder + "/../SnugLang/" + chosen + ".txt");
  if (!QFile::exists(own.fileName()))
    own.setFileName(folder + "/../SnugLang/" + chosen.section('-', 0, 0) + ".txt");
  if (!chosen.isEmpty() && own.open(QIODevice::ReadOnly))
    for (const QString &line : QString::fromUtf8(own.readAll()).split('\n'))
    {
      const int equals = line.indexOf('=');
      if (equals > 0 && !line.startsWith(';'))
        g_Words.insert(plain(line.left(equals)).toLower(), line.mid(equals + 1).trimmed());
    }
  QList<int> ids = english.keys();
  std::sort(ids.begin(), ids.end());
  for (const int id : ids)
  {
    const QString key = plain(english[id]).toLower();
    if (other.contains(id) && !g_Words.contains(key))
      g_Words.insert(key, other[id]);
  }
}

QString text(const char *english, const char *as)
{
  const QString source = QString::fromUtf8(english);
  const QString found = g_Words.value(plain(as ? QString::fromUtf8(as) : source).toLower());
  if (found.isEmpty())
    return source;
  // the end of the English text, and its "&" for the keyboard
  QString result = source.contains('&') ? found : plain(found);
  if (source.contains('&'))
    while (result.endsWith('.') || result.endsWith(':') || result.endsWith(QChar(0xFF1A)))
      result.chop(1);
  for (const char *end : { ":", "…", "..." })
    if (source.endsWith(QString::fromUtf8(end)))
      return result + QString::fromUtf8(end);
  return result;
}

}
