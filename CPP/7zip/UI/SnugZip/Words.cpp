// Words.cpp

#include "StdAfx.h"

#include "../../../Common/StringConvert.h"
#include "../../../Common/UTFConvert.h"

#include "../../../Windows/DLL.h"
#include "../../../Windows/FileIO.h"

#include "../FileManager/RegistryUtils.h"

#include "Words.h"

using namespace NWindows;

namespace NSnug {

static bool g_Loaded;
static UString g_Language; // as 7-Zip stores it: empty for the language of Windows
static UString g_Text;     // the whole file

static bool ReadFile_(const UString &language)
{
  const FString path = NDLL::GetModuleDirPrefix() + FTEXT("SnugLang") FSTRING_PATH_SEPARATOR + us2fs(language) + FTEXT(".txt");
  NFile::NIO::CInFile file;
  UInt64 length = 0;
  if (!file.Open(path) || !file.GetLength(length) || length == 0 || length > (1 << 16))
    return false;
  AString data;
  size_t size = (size_t)length;
  if (!file.ReadFull(data.GetBuf((unsigned)size), size, size))
    size = 0;
  data.ReleaseBuf_SetEnd((unsigned)size);
  if (!ConvertUTF8ToUnicode(data, g_Text))
    return false;
  g_Text.Replace(L"\r", L"");
  g_Text.InsertAtFront(L'\n');
  g_Text.Add_LF();
  return true;
}

static void Load()
{
  UString language;
  ReadRegLang(language);
  if (g_Loaded && language == g_Language)
    return;
  g_Loaded = true;
  g_Language = language;
  g_Text.Empty();

  if (language == L"-") // English was chosen
    return;
  if (language.IsEmpty())
  {
    // "de", "AT". LCIDToLocaleName() is not there in all builds of 7-Zip
    const LCID lcid = MAKELCID(::GetUserDefaultUILanguage(), SORT_DEFAULT);
    wchar_t name[16], country[16];
    if (!::GetLocaleInfoW(lcid, LOCALE_SISO639LANGNAME, name, 16)
        || !::GetLocaleInfoW(lcid, LOCALE_SISO3166CTRYNAME, country, 16))
      return;
    language = name;
    language.Add_Minus();
    language += country;
  }
  language.MakeLower_Ascii();
  if (language.IsPrefixedBy_Ascii_NoCase("zh"))
    language = (language.Find(L"tw") >= 0 || language.Find(L"hk") >= 0 || language.Find(L"hant") >= 0) ? L"zh-tw" : L"zh-cn";
  if (ReadFile_(language))
    return;
  const int dash = language.Find(L'-');
  if (dash > 0)
  {
    language.DeleteFrom((unsigned)dash);
    ReadFile_(language);
  }
}

UString Tr(const char *english)
{
  Load();
  UString key (L"\n");
  key += english;
  key.Add_Char('=');
  const int pos = g_Text.Find(key);
  if (pos < 0)
    return UString(english);
  const unsigned start = (unsigned)pos + key.Len();
  const int end = g_Text.Find(L'\n', start);
  return g_Text.Mid(start, (unsigned)end - start);
}

}
