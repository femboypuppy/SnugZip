// RegistryContextMenu.h
// Modified for SnugZip, 2026-12-26. See MODIFICATIONS.md

#ifndef ZIP7_INC_REGISTRY_CONTEXT_MENU_H
#define ZIP7_INC_REGISTRY_CONTEXT_MENU_H

#ifndef UNDER_CE

bool CheckContextMenuHandler(const UString &path, UInt32 wow = 0);
LONG SetContextMenuHandler(bool setMode, const UString &path, UInt32 wow = 0);

// it deletes the keys that SetContextMenuHandler(false) doesn't delete
void DeleteContextMenuKeys();

#endif

#endif
