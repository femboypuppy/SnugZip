// Safety.h : warnings before files leave an archive, and passwords

#ifndef SNUGZIP_INC_SAFETY_H
#define SNUGZIP_INC_SAFETY_H

#include "../../../Common/MyString.h"
#include "../../../Common/MyVector.h"

namespace NSnug {

// a program that is named like a document, as "photo.jpg.exe"
bool IsDisguisedName(const wchar_t *path);

/* Asks the user if something is wrong. false: do not extract.
   "unpacked" is the size of what is extracted, "packed" the size of the archive file,
   "folder" is where it goes (it does not need to be there yet) */
bool AskBeforeExtract(UInt64 unpacked, UInt64 packed, const wchar_t *folder, const UStringVector &disguised);

// 0 (weak) to 3 (strong)
unsigned PasswordStrength(const wchar_t *password);

// 16 letters and digits from the random numbers of Windows, or an empty string
UString SuggestPassword();

}

#endif
