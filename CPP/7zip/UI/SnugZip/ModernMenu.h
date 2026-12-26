// ModernMenu.h : the Windows 11 context menu, which needs a registered MSIX package

#ifndef SNUGZIP_INC_MODERN_MENU_H
#define SNUGZIP_INC_MODERN_MENU_H

namespace NSnug {

bool IsWindows11();

// for the current user
bool IsModernMenuRegistered();

// the installer puts the package next to the program. The portable version has no package.
bool IsModernMenuAvailable();

bool SetModernMenu(bool enable);

// Explorer shows the package's items in its classic menu too, so the classic handler must hide there
bool NeedHideClassicMenu();

}

#endif
