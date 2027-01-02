// Safety.h : warnings before files leave an archive, and passwords

#pragma once

#include <QString>

namespace Safety {

// a program that is named like a document, as "photo.jpg.sh"
bool isDisguisedName(const QString &path);

// much more than the archive file, as a "zip bomb" is. Both in bytes
bool isHuge(qint64 unpacked, qint64 packed);

// 0 (weak) to 3 (strong)
int passwordStrength(const QString &password);

// 16 letters and digits from the random numbers of the system
QString suggestPassword();

}
