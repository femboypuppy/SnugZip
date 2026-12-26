// ModernMenu.cpp

#include "StdAfx.h"

#include "../../../Common/StringConvert.h"

#include "../../../Windows/DLL.h"
#include "../../../Windows/FileFind.h"
#include "../../../Windows/Registry.h"

#include "ModernMenu.h"

using namespace NWindows;

namespace NSnug {

#define PACKAGE_FILE_NAME  "SnugZipMenu.msix"
#define SCRIPT_FILE_NAME   "SnugZipMenu.ps1"
#define PACKAGE_KEY_PREFIX "SnugZip.SnugZip_"

bool IsWindows11()
{
  // GetVersionEx() depends on the manifest of the host process
  typedef LONG (WINAPI *Func_RtlGetVersion)(OSVERSIONINFOW *);
  const Func_RtlGetVersion f = Z7_GET_PROC_ADDRESS(
      Func_RtlGetVersion, ::GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
  OSVERSIONINFOW vi;
  memset(&vi, 0, sizeof(vi));
  vi.dwOSVersionInfoSize = sizeof(vi);
  return f && f(&vi) == 0 && vi.dwBuildNumber >= 22000;
}

bool IsModernMenuRegistered()
{
  NRegistry::CKey key;
  if (key.Open(HKEY_CURRENT_USER, TEXT("Software\\Classes\\Local Settings\\Software\\Microsoft\\Windows")
      TEXT("\\CurrentVersion\\AppModel\\Repository\\Packages"), KEY_READ) != ERROR_SUCCESS)
    return false;
  CSysStringVector names;
  if (key.EnumKeys(names) != ERROR_SUCCESS)
    return false;
  FOR_VECTOR (i, names)
    if (names[i].IsPrefixedBy_Ascii_NoCase(PACKAGE_KEY_PREFIX))
      return true;
  return false;
}

bool IsModernMenuAvailable()
{
  const FString prefix = NDLL::GetModuleDirPrefix();
  return IsWindows11()
      && NFile::NFind::DoesFileExist_Raw(prefix + FString(PACKAGE_FILE_NAME))
      && NFile::NFind::DoesFileExist_Raw(prefix + FString(SCRIPT_FILE_NAME));
}

bool SetModernMenu(bool enable)
{
  wchar_t sysDir[MAX_PATH + 2];
  const UINT len = ::GetSystemDirectoryW(sysDir, MAX_PATH);
  if (len == 0 || len >= MAX_PATH)
    return false;
  UString exe (sysDir);
  exe += "\\WindowsPowerShell\\v1.0\\powershell.exe";

  UString cmd ("\"");
  cmd += exe;
  cmd += "\" -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \"";
  cmd += fs2us(NDLL::GetModuleDirPrefix());
  cmd += SCRIPT_FILE_NAME "\" -Action ";
  cmd += enable ? "Register" : "Unregister";

  STARTUPINFOW si;
  memset(&si, 0, sizeof(si));
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi;
  const HCURSOR oldCursor = ::SetCursor(::LoadCursor(NULL, IDC_WAIT));
  const BOOL created = ::CreateProcessW(exe, cmd.GetBuf(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
  if (created)
  {
    ::WaitForSingleObject(pi.hProcess, 60 * 1000);
    ::CloseHandle(pi.hThread);
    ::CloseHandle(pi.hProcess);
  }
  ::SetCursor(oldCursor);
  return IsModernMenuRegistered() == enable;
}

bool NeedHideClassicMenu()
{
  wchar_t path[MAX_PATH + 2];
  const DWORD len = ::GetModuleFileNameW(NULL, path, MAX_PATH);
  if (len == 0 || len >= MAX_PATH)
    return false;
  const UString s (path);
  const wchar_t *name = s.Ptr((unsigned)(s.ReverseFind_PathSepar() + 1));
  return StringsAreEqualNoCase_Ascii(name, "explorer.exe") && IsModernMenuRegistered();
}

}
