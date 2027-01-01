// SnugZip.h : names and version of the SnugZip fork (also included by .rc files)

#ifndef SNUGZIP_INC_SNUGZIP_H
#define SNUGZIP_INC_SNUGZIP_H

#define SNUG_VER_MAJOR 1
#define SNUG_VER_MINOR 5
#define SNUG_VER_PATCH 0
#define SNUG_VERSION "1.5.0"

#define SNUG_URL "https://github.com/femboypuppy/SnugZip"
#define SNUG_UPSTREAM_URL "https://github.com/ip7z/7zip"

#define SNUG_EXE_FM      "SnugZip.exe"
#define SNUG_EXE_GUI     "SnugZipG.exe"
#define SNUG_DLL_SHELL   "SnugZipShell.dll"
#define SNUG_DLL_SHELL32 "SnugZipShell32.dll"

// These must stay different from upstream 7-Zip, so both programs can be installed together.
#define SNUG_CLSID_CLASSIC_STR "{6E1B7A0C-52D4-4C1F-9B7E-3A5D0C8F41A1}"
#define SNUG_CLSID_MODERN_STR  "{6E1B7A0C-52D4-4C1F-9B7E-3A5D0C8F41A2}"  // also in packaging/AppxManifest.xml

#endif
