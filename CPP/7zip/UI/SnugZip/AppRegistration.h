// AppRegistration.h

#ifndef SNUGZIP_INC_APP_REGISTRATION_H
#define SNUGZIP_INC_APP_REGISTRATION_H

#include "../../../Common/MyString.h"

namespace NSnug {

/* "SnugZip.exe --register-app" and "--unregister-app", for the installer. They need administrator rights.
   It returns false, if (command) is another command. */
bool RunAppCommand(const UString &command, int &exitCode);

// The program that Windows really starts for the file type. It's empty, if there is no such program.
UString GetDefaultAppName(const UString &ext);

void OpenDefaultAppsSettings(HWND owner);

}

#endif
