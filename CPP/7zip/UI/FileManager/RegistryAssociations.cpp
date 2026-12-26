// RegistryAssociations.cpp
// Modified for SnugZip, 2026-12-26. See MODIFICATIONS.md

#include "StdAfx.h"

#include "../../../Common/IntToString.h"
#include "../../../Common/StringConvert.h"
#include "../../../Common/StringToInt.h"

#include "../../../Windows/Registry.h"

#include "RegistryAssociations.h"

using namespace NWindows;
using namespace NRegistry;

namespace NRegistryAssoc {
  
// static NSynchronization::CCriticalSection g_CriticalSection;

static const TCHAR * const kClasses = TEXT("Software\\Classes\\");
// static const TCHAR * const kShellNewKeyName = TEXT("ShellNew");
// static const TCHAR * const kShellNewDataValueName = TEXT("Data");
static const TCHAR * const kDefaultIconKeyName = TEXT("DefaultIcon");
static const TCHAR * const kShellKeyName = TEXT("shell");
static const TCHAR * const kOpenKeyName = TEXT("open");
static const TCHAR * const kCommandKeyName = TEXT("command");
static const char * const k7zipPrefix = "SnugZip.";

// the program that was associated before SnugZip. It's a value in the ".ext" key
static const TCHAR * const kPreviousValueName = TEXT("SnugZip.Previous");

CSysString GetProgId(const CSysString &ext)
{
  return CSysString(k7zipPrefix) + ext;
}

static CSysString GetFullKeyPath(HKEY hkey, const CSysString &name)
{
  CSysString s;
  if (hkey != HKEY_CLASSES_ROOT)
    s = kClasses;
  return s + name;
}

static CSysString GetExtKeyPath(HKEY hkey, const CSysString &ext)
{
  return GetFullKeyPath(hkey, (TEXT(".")) + ext);
}

bool CShellExtInfo::ReadFromRegistry(HKEY hkey, const CSysString &ext)
{
  ProgramKey.Empty();
  IconPath.Empty();
  IconIndex = -1;
  // NSynchronization::CCriticalSectionLock lock(g_CriticalSection);
  {
    CKey extKey;
    if (extKey.Open(hkey, GetExtKeyPath(hkey, ext), KEY_READ) != ERROR_SUCCESS)
      return false;
    if (extKey.QueryValue(NULL, ProgramKey) != ERROR_SUCCESS)
      return false;
  }
  {
    CKey iconKey;
 
    if (iconKey.Open(hkey, GetFullKeyPath(hkey, ProgramKey + CSysString(CHAR_PATH_SEPARATOR) + kDefaultIconKeyName), KEY_READ) == ERROR_SUCCESS)
    {
      UString value;
      if (iconKey.QueryValue(NULL, value) == ERROR_SUCCESS)
      {
        const int pos = value.ReverseFind(L',');
        IconPath = value;
        if (pos >= 0)
        {
          const wchar_t *end;
          const Int32 index = ConvertStringToInt32((const wchar_t *)value + pos + 1, &end);
          if (*end == 0)
          {
            // 9.31: if there is no icon index, we use -1. Is it OK?
            if (pos != (int)value.Len() - 1)
              IconIndex = (int)index;
            IconPath.SetFrom(value, (unsigned)pos);
          }
        }
      }
    }
  }
  return true;
}

bool CShellExtInfo::IsIt7Zip() const
{
  return ProgramKey.IsPrefixedBy_Ascii_NoCase(k7zipPrefix);
}

void DeleteKeyIfEmpty(HKEY hkey, const CSysString &path)
{
  DWORD numKeys = 1, numValues = 1;
  {
    CKey key;
    if (key.Open(hkey, path, KEY_READ) != ERROR_SUCCESS)
      return;
    if (::RegQueryInfoKey(key, NULL, NULL, NULL, &numKeys, NULL, NULL, &numValues, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
      return;
  }
  if (numKeys == 0 && numValues == 0)
    ::RegDeleteKey(hkey, path);
}

LONG DeleteShellExtensionInfo(HKEY hkey, const CSysString &ext)
{
  // NSynchronization::CCriticalSectionLock lock(g_CriticalSection);
  const CSysString extPath = GetExtKeyPath(hkey, ext);
  LONG res;
  {
    CKey extKey;
    res = extKey.Open(hkey, extPath, KEY_READ | KEY_WRITE);
    if (res == ERROR_FILE_NOT_FOUND)
      return ERROR_SUCCESS;
    if (res != ERROR_SUCCESS)
      return res;

    CSysString previous;
    CShellExtInfo info;
    info.ReadFromRegistry(hkey, ext);
    if (info.IsIt7Zip())
      extKey.QueryValue(kPreviousValueName, previous);
    // other programs can store another values in that key. So we don't delete the whole key.
    if (previous.IsEmpty())
      res = extKey.DeleteValue((LPCTSTR)NULL);
    else
      res = extKey.SetValue((LPCTSTR)NULL, (LPCTSTR)previous);
    if (res == ERROR_FILE_NOT_FOUND)
      res = ERROR_SUCCESS;
    if (res == ERROR_SUCCESS)
      extKey.DeleteValue(kPreviousValueName);
  }
  DeleteKeyIfEmpty(hkey, extPath);

  // The installed version registers its keys in HKEY_LOCAL_MACHINE for the "Default apps" settings.
  if (hkey != HKEY_LOCAL_MACHINE)
  {
    CKey rootKey;
    rootKey.Attach(hkey);
    rootKey.RecurseDeleteKey(GetFullKeyPath(hkey, GetProgId(ext)));
    rootKey.Detach();
  }
  return res;
}

LONG CreateProgId(HKEY hkey,
    const CSysString &progId,
    const UString &programTitle,
    const UString &programOpenCommand,
    const UString &iconPath, int iconIndex)
{
  CKey programKey;
  LONG res = programKey.Create(hkey, GetFullKeyPath(hkey, progId));
  if (res != ERROR_SUCCESS)
    return res;
  programKey.SetValue(NULL, programTitle);
  {
    CKey iconKey;
    UString iconPathFull = iconPath;
    if (iconIndex < 0)
      iconIndex = 0;
    iconPathFull.Add_Char(',');
    iconPathFull.Add_UInt32((UInt32)iconIndex);
    iconKey.Create(programKey, kDefaultIconKeyName);
    iconKey.SetValue(NULL, iconPathFull);
  }

  CKey shellKey;
  shellKey.Create(programKey, kShellKeyName);
  shellKey.SetValue(NULL, TEXT(""));

  CKey openKey;
  openKey.Create(shellKey, kOpenKeyName);
  openKey.SetValue(NULL, TEXT(""));
  
  CKey commandKey;
  res = commandKey.Create(openKey, kCommandKeyName);
  if (res == ERROR_SUCCESS)
    res = commandKey.SetValue(NULL, programOpenCommand);
  return res;
}

LONG AddShellExtensionInfo(HKEY hkey,
    const CSysString &ext,
    const UString &programTitle,
    const UString &programOpenCommand,
    const UString &iconPath, int iconIndex
    // , const void *shellNewData, int shellNewDataSize
    )
{
  // NSynchronization::CCriticalSectionLock lock(g_CriticalSection);
  CShellExtInfo old;
  old.ReadFromRegistry(hkey, ext);

  const CSysString progId = GetProgId(ext);
  LONG res = CreateProgId(hkey, progId, programTitle, programOpenCommand, iconPath, iconIndex);
  if (res != ERROR_SUCCESS)
    return res;

  CKey extKey;
  res = extKey.Create(hkey, GetExtKeyPath(hkey, ext));
  if (res != ERROR_SUCCESS)
    return res;
  if (!old.ProgramKey.IsEmpty() && !old.IsIt7Zip())
    extKey.SetValue(kPreviousValueName, (LPCTSTR)old.ProgramKey);
  return extKey.SetValue((LPCTSTR)NULL, (LPCTSTR)progId);
}

}
