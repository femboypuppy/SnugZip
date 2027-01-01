// Lang.h : the words of the window in the language of the system, from the translation files of 7-Zip

#pragma once

#include <QString>
#include <QStringList>

namespace Lang {

// reads "en.ttt" and the file of the first of these languages that is there, such as "de-AT"
void load(const QString &folder, const QStringList &languages);

/* The translation of "english". "as" is the text of 7-Zip to look for, if it is another one.
   A text that 7-Zip does not have stays in English. */
QString text(const char *english, const char *as = nullptr);

}
