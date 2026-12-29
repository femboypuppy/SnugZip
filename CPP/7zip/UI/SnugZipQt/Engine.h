// Engine.h : runs the 7-Zip command line program (snugz) and reads its output

#pragma once

#include <QProcess>
#include <QString>
#include <QStringList>
#include <QVector>

namespace Engine {

struct Entry
{
  QString path;
  qint64 size = 0;
  qint64 packed = 0;
  QString modified;
  bool dir = false;
  bool encrypted = false;
  bool dot = false;   // the name in the archive starts with "./" (it is not in "path")
};

QString program(); // $SNUGZ, or "snugz" next to this program

/* Runs "snugz <command> -- <names>". The first name is the archive.
   The password goes to standard input, so other users don't see it in the process list. */
void start(QProcess &process, const QStringList &command, const QStringList &names,
    const QString &password = QString(), const QString &folder = QString());

QVector<Entry> parseList(const QByteArray &output, const QString &archive);

// a path from an archive that stays inside the folder where it is extracted
bool isSafePath(const QString &path);

}
