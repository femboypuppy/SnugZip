// SnugSettings.cpp

#include "StdAfx.h"

#include "../../../Windows/Registry.h"

#include "SizeUnits.h"
#include "SnugSettings.h"
#include "Theme.h"

using namespace NWindows;

namespace NSnug {

static LPCTSTR const kKeyPath = TEXT("Software\\SnugZip\\FM");

static LPCTSTR const kTheme = TEXT("Theme");
static LPCTSTR const kSizeUnit = TEXT("SizeUnit");
static LPCTSTR const kPackSizeUnit = TEXT("PackSizeUnit");
static LPCTSTR const kUpdates = TEXT("UpdateCheck");
static LPCTSTR const kAccent = TEXT("Accent");

static unsigned ReadEnum(NRegistry::CKey &key, LPCTSTR name, unsigned numValues, unsigned defaultValue)
{
  UInt32 value;
  if (key.GetValue_UInt32_IfOk(name, value) != ERROR_SUCCESS || value >= numValues)
    return defaultValue;
  return value;
}

void CSnugSettings::Load()
{
  NRegistry::CKey key;
  // if there is no key, then all reads fail and return default values
  key.Open(HKEY_CURRENT_USER, kKeyPath, KEY_READ);
  Theme = ReadEnum(key, kTheme, kTheme_Count, kTheme_System);
  SizeUnit = ReadEnum(key, kSizeUnit, kUnit_Count, kUnit_Auto);
  PackSizeUnit = ReadEnum(key, kPackSizeUnit, kUnit_Count, kUnit_Auto);
  Updates = ReadEnum(key, kUpdates, 2, 1);
  Accent = ReadEnum(key, kAccent, kNumAccents + 1, 0);
}

void CSnugSettings::Save() const
{
  NRegistry::CKey key;
  if (key.Create(HKEY_CURRENT_USER, kKeyPath) != ERROR_SUCCESS)
    return;
  key.SetValue(kTheme, (UInt32)Theme);
  key.SetValue(kSizeUnit, (UInt32)SizeUnit);
  key.SetValue(kPackSizeUnit, (UInt32)PackSizeUnit);
  key.SetValue(kUpdates, (UInt32)Updates);
  key.SetValue(kAccent, (UInt32)Accent);
}

}
