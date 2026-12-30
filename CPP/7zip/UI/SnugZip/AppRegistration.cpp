// AppRegistration.cpp

#include "StdAfx.h"

#include <shlobj.h>
#include <shlwapi.h>

#include "../../../Common/StringConvert.h"

#include "../../../Windows/DLL.h"
#include "../../../Windows/FileFind.h"
#include "../../../Windows/Registry.h"

#include "../Explorer/RegistryContextMenu.h"
#include "../FileManager/FilePlugins.h"
#include "../FileManager/RegistryAssociations.h"

#include "AppRegistration.h"
#include "SnugZip.h"
#include "UpdateCheck.h"

using namespace NWindows;

namespace NSnug {

#define kAppKey "Software\\SnugZip"
#define kCapabilitiesKey kAppKey "\\Capabilities"
static LPCTSTR const kRegisteredApps = TEXT("Software\\RegisteredApplications");

static LONG CreateKeyLM(NRegistry::CKey &key, const CSysString &name)
{
  return key.Create(HKEY_LOCAL_MACHINE, name);
}

// It makes SnugZip available in "Open with" and in "Default apps". It doesn't change existing associations.
static LONG RegisterApp()
{
  const UString dir = fs2us(NDLL::GetModuleDirPrefix());
  const UString exe = dir + UString(SNUG_EXE_FM);

  NRegistry::CKey cap;
  LONG res = CreateKeyLM(cap, TEXT(kCapabilitiesKey));
  if (res != ERROR_SUCCESS)
    return res;
  cap.SetValue(L"ApplicationName", L"SnugZip");
  cap.SetValue(L"ApplicationDescription", L"File archiver, an unofficial fork of 7-Zip");
  cap.SetValue(L"ApplicationIcon", exe + L",0");

  NRegistry::CKey assoc;
  res = CreateKeyLM(assoc, TEXT(kCapabilitiesKey "\\FileAssociations"));
  if (res != ERROR_SUCCESS)
    return res;

  UString command ('\"');
  command += exe;
  command += "\" \"%1\"";

  CExtDatabase db;
  db.Read();
  FOR_VECTOR (i, db.Exts)
  {
    const CExtPlugins &e = db.Exts[i];
    const CSysString ext = GetSystemString(e.Ext);
    const CSysString progId = NRegistryAssoc::GetProgId(ext);
    const LONG res2 = NRegistryAssoc::CreateProgId(HKEY_LOCAL_MACHINE, progId,
        e.Ext + L" Archive", command, e.Plugins[0].IconPath, e.Plugins[0].IconIndex);
    if (res2 != ERROR_SUCCESS)
    {
      res = res2;
      continue;
    }
    NRegistry::CKey openWith;
    if (CreateKeyLM(openWith, CSysString(TEXT("Software\\Classes\\.")) + ext + TEXT("\\OpenWithProgids")) == ERROR_SUCCESS)
      openWith.SetValue(progId, TEXT(""));
    assoc.SetValue(CSysString(TEXT(".")) + ext, progId);
  }

  {
    NRegistry::CKey key;
    if (CreateKeyLM(key, kRegisteredApps) == ERROR_SUCCESS)
      key.SetValue(TEXT("SnugZip"), TEXT(kCapabilitiesKey));
  }

  const UString shellDll = dir + UString(SNUG_DLL_SHELL);
  if (NFile::NFind::DoesFileExist_Raw(us2fs(shellDll)))
  {
    const LONG res2 = SetContextMenuHandler(true, shellDll);
    if (res == ERROR_SUCCESS)
      res = res2;
  }
  #ifdef _WIN64
  const UString shellDll32 = dir + UString(SNUG_DLL_SHELL32);
  if (NFile::NFind::DoesFileExist_Raw(us2fs(shellDll32)))
    SetContextMenuHandler(true, shellDll32, KEY_WOW64_32KEY);
  #endif
  return res;
}


static void UnregisterApp()
{
  // the list of file types from the registration, because another version can have another list
  CSysStringVector exts;
  {
    NRegistry::CKey key;
    if (key.Open(HKEY_LOCAL_MACHINE, TEXT(kCapabilitiesKey "\\FileAssociations"), KEY_READ) == ERROR_SUCCESS)
      for (DWORD i = 0;; i++)
      {
        TCHAR name[256];
        DWORD len = Z7_ARRAY_SIZE(name);
        if (::RegEnumValue(key, i, name, &len, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
          break;
        if (name[0] == '.')
          exts.Add(name + 1);
      }
  }

  const HKEY roots[] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
  FOR_VECTOR (i, exts)
  {
    const CSysString &ext = exts[i];
    const CSysString progId = NRegistryAssoc::GetProgId(ext);
    for (unsigned k = 0; k < Z7_ARRAY_SIZE(roots); k++)
    {
      NRegistryAssoc::CShellExtInfo info;
      if (info.ReadFromRegistry(roots[k], ext) && info.IsIt7Zip())
        NRegistryAssoc::DeleteShellExtensionInfo(roots[k], ext);
      NRegistry::CKey root;
      root.Attach(roots[k]);
      root.RecurseDeleteKey(CSysString(TEXT("Software\\Classes\\")) + progId);
      root.Detach();
    }
    const CSysString extKey = CSysString(TEXT("Software\\Classes\\.")) + ext;
    {
      NRegistry::CKey openWith;
      if (openWith.Open(HKEY_LOCAL_MACHINE, extKey + TEXT("\\OpenWithProgids")) == ERROR_SUCCESS)
        openWith.DeleteValue(progId);
    }
    NRegistryAssoc::DeleteKeyIfEmpty(HKEY_LOCAL_MACHINE, extKey + TEXT("\\OpenWithProgids"));
    NRegistryAssoc::DeleteKeyIfEmpty(HKEY_LOCAL_MACHINE, extKey);
  }

  {
    NRegistry::CKey key;
    if (key.Open(HKEY_LOCAL_MACHINE, kRegisteredApps) == ERROR_SUCCESS)
      key.DeleteValue(TEXT("SnugZip"));
  }
  {
    NRegistry::CKey root;
    root.Attach(HKEY_LOCAL_MACHINE);
    root.RecurseDeleteKey(TEXT(kCapabilitiesKey));
    root.Detach();
  }
  NRegistryAssoc::DeleteKeyIfEmpty(HKEY_LOCAL_MACHINE, TEXT(kAppKey));

  SetContextMenuHandler(false, UString());
  #ifdef _WIN64
  SetContextMenuHandler(false, UString(), KEY_WOW64_32KEY);
  #endif
  DeleteContextMenuKeys();
}


bool RunAppCommand(const UString &command, int &exitCode)
{
  if (command.IsEqualTo("--latest-version"))
  {
    // the exit code is 0x010300 for 1.3.0. tests\smoke.ps1 uses it
    exitCode = (int)GetLatestVersion();
    return true;
  }
  if (command.IsEqualTo("--register-app"))
    exitCode = (RegisterApp() == ERROR_SUCCESS) ? 0 : 1;
  else if (command.IsEqualTo("--unregister-app"))
  {
    UnregisterApp();
    exitCode = 0;
  }
  else
    return false;
  ::SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
  return true;
}


UString GetDefaultAppName(const UString &ext)
{
  wchar_t s[256];
  DWORD len = Z7_ARRAY_SIZE(s);
  const HRESULT res = ::AssocQueryStringW((ASSOCF)0x400, // ASSOCF_INIT_IGNOREUNKNOWN
      ASSOCSTR_FRIENDLYAPPNAME, L"." + ext, L"open", s, &len);
  return res == S_OK ? UString(s) : UString();
}


void OpenDefaultAppsSettings(HWND owner)
{
  // Windows 11 opens the page of our program. Windows 10 ignores the parameter
  if ((INT_PTR)::ShellExecuteW(owner, NULL, L"ms-settings:defaultapps?registeredAppMachine=SnugZip", NULL, NULL, SW_SHOWNORMAL) <= 32)
    ::ShellExecuteW(owner, NULL, L"control.exe", L"/name Microsoft.DefaultPrograms", NULL, SW_SHOWNORMAL);
}

}
