// RegistryAssociations.h
// Modified for SnugZip, 2026-12-26. See MODIFICATIONS.md

#ifndef ZIP7_INC_REGISTRY_ASSOCIATIONS_H
#define ZIP7_INC_REGISTRY_ASSOCIATIONS_H

#include "../../../Common/MyString.h"

namespace NRegistryAssoc {

  struct CShellExtInfo
  {
    CSysString ProgramKey;
    UString IconPath;
    int IconIndex;

    bool ReadFromRegistry(HKEY hkey, const CSysString &ext);
    bool IsIt7Zip() const;
  };

  CSysString GetProgId(const CSysString &ext);

  LONG CreateProgId(HKEY hkey,
      const CSysString &progId,
      const UString &programTitle,
      const UString &programOpenCommand,
      const UString &iconPath, int iconIndex);

  void DeleteKeyIfEmpty(HKEY hkey, const CSysString &path);

  // It restores the association that was replaced by AddShellExtensionInfo()
  LONG DeleteShellExtensionInfo(HKEY hkey, const CSysString &ext);

  LONG AddShellExtensionInfo(HKEY hkey,
      const CSysString &ext,
      const UString &programTitle,
      const UString &programOpenCommand,
      const UString &iconPath, int iconIndex
      // , const void *shellNewData, int shellNewDataSize
      );
}

#endif
