// Safety.cpp : the same rules as CPP/7zip/UI/SnugZip/Safety.cpp

#include "Safety.h"

#include <QRandomGenerator>
#include <QSet>
#include <QStringList>

namespace Safety {

bool isDisguisedName(const QString &path)
{
  const QString name = path.section('/', -1).toLower();
  if (name.contains(QChar(0x202E))) // writes the rest of the name from right to left
    return true;
  static const QStringList programs = QString("exe scr com bat cmd pif msi vbs vbe js jse wsf wsh hta lnk jar ps1 cpl reg sh run appimage desktop").split(' ');
  static const QStringList documents = QString("pdf doc docx xls xlsx ppt pptx txt rtf odt jpg jpeg png gif bmp mp3 mp4 avi mkv mov wav").split(' ');
  const int dot = name.lastIndexOf('.');
  if (dot <= 0 || !programs.contains(name.mid(dot + 1)))
    return false;
  const QString rest = name.left(dot).trimmed();
  const int dot2 = rest.lastIndexOf('.');
  return dot2 > 0 && documents.contains(rest.mid(dot2 + 1));
}

bool isHuge(qint64 unpacked, qint64 packed)
{
  return unpacked >= (qint64(1) << 30) && unpacked / 100 > packed;
}

int passwordStrength(const QString &password)
{
  bool lower = false, upper = false, digit = false, other = false;
  QSet<QChar> unique;
  for (const QChar c : password)
  {
    if (c >= 'a' && c <= 'z') lower = true;
    else if (c >= 'A' && c <= 'Z') upper = true;
    else if (c >= '0' && c <= '9') digit = true;
    else other = true;
    unique.insert(c);
  }
  int pool = (lower ? 26 : 0) + (upper ? 26 : 0) + (digit ? 10 : 0) + (other ? 30 : 0);
  int bitsPerChar = 0;
  for (; pool > 1; pool >>= 1)
    bitsPerChar++;
  // a letter that is there again adds little
  const int bits = bitsPerChar * (int(unique.size()) + int(password.size() - unique.size()) / 4);
  const QString low = password.toLower();
  if (bits < 40 || low.contains("password") || low.contains("qwerty") || low.contains("123456"))
    return 0;
  return bits < 56 ? 1 : bits < 72 ? 2 : 3;
}

QString suggestPassword()
{
  // without the letters and digits that look alike
  static const QString letters = "abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  QString password;
  // none twice: a repeated one counts for less in passwordStrength
  while (password.size() < 16)
  {
    const QChar c = letters[QRandomGenerator::system()->bounded(int(letters.size()))];
    if (!password.contains(c))
      password += c;
  }
  return password;
}

}
