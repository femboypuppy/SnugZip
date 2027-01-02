// Safety.cpp

#include "StdAfx.h"

#include <wincrypt.h>

#include "../../../Common/Defs.h"

#include "Safety.h"
#include "Theme.h"
#include "Words.h"

namespace NSnug {

static const UInt64 kHuge = (UInt64)1 << 30;  // 1 GB
static const unsigned kHugeRatio = 100;

static bool IsOneOf(const UString &ext, const char *list)
{
  // "list" is " a b c "
  UString s (L" ");
  s += ext;
  s.Add_Space();
  return !ext.IsEmpty() && UString(list).Find(s) >= 0;
}

bool IsDisguisedName(const wchar_t *path)
{
  UString name (path);
  const int slash = MyMax(name.ReverseFind(L'/'), name.ReverseFind(L'\\'));
  name.DeleteFrontal((unsigned)(slash + 1));
  if (name.Find((wchar_t)0x202E) >= 0) // writes the rest of the name from right to left
    return true;
  name.MakeLower_Ascii();
  const int dot = name.ReverseFind(L'.');
  if (dot <= 0 || !IsOneOf(UString(name.Ptr((unsigned)dot + 1)),
      " exe scr com bat cmd pif msi vbs vbe js jse wsf wsh hta lnk jar ps1 cpl reg "))
    return false;
  name.DeleteFrom((unsigned)dot);
  name.TrimRight();
  const int dot2 = name.ReverseFind(L'.');
  return dot2 > 0 && IsOneOf(UString(name.Ptr((unsigned)dot2 + 1)),
      " pdf doc docx xls xlsx ppt pptx txt rtf odt jpg jpeg png gif bmp mp3 mp4 avi mkv mov wav ");
}

static void AddSize(UString &s, UInt64 size)
{
  s.Add_UInt64(size >> 30);
  s.Add_Dot();
  s.Add_UInt32((UInt32)((size >> 20) & 1023) * 10 >> 10);
  s += " GB";
}

static UInt64 FreeSpace(const wchar_t *folder)
{
  UString path (folder);
  for (;;)
  {
    ULARGE_INTEGER free;
    if (::GetDiskFreeSpaceExW(path.IsEmpty() ? L"." : path.Ptr(), &free, NULL, NULL))
      return free.QuadPart;
    if (!path.IsEmpty() && path.Back() == L'\\')
      path.DeleteBack();
    const int slash = path.ReverseFind(L'\\');
    if (slash < 0)
      return (UInt64)(Int64)-1;
    path.DeleteFrom((unsigned)slash + 1);
  }
}

static bool Ask(const UString &text)
{
  ThemeCurrentThread(); // 7zG asks from a thread of its own
  return ::MessageBoxW(NULL, text, L"SnugZip",
      MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING | MB_SETFOREGROUND | MB_TASKMODAL) == IDYES;
}

bool AskBeforeExtract(UInt64 unpacked, UInt64 packed, const wchar_t *folder, const UStringVector &disguised)
{
  const UInt64 free = FreeSpace(folder);
  if (unpacked > free || (unpacked >= kHuge && unpacked / kHugeRatio > packed))
  {
    UString s = Tr(unpacked > free ? "There is not enough free space for this." : "This archive unpacks to much more than its size.");
    s.Add_LF();
    AddSize(s, unpacked);
    s.Add_LF();
    s.Add_LF();
    s += Tr("Extract it anyway?");
    if (!Ask(s))
      return false;
  }
  if (!disguised.IsEmpty())
  {
    UString s = Tr("These are programs, but they are named like documents:");
    s.Add_LF();
    for (unsigned i = 0; i < disguised.Size() && i < 5; i++)
    {
      s.Add_LF();
      UString name = disguised[i];
      name.Replace(UString((wchar_t)0x202E), UString("[RLO]"));
      s += name;
    }
    s.Add_LF();
    s.Add_LF();
    s += Tr("Extract it anyway?");
    if (!Ask(s))
      return false;
  }
  return true;
}

unsigned PasswordStrength(const wchar_t *password)
{
  UString s (password);
  unsigned pool = 0, unique = 0;
  bool lower = false, upper = false, digit = false, other = false;
  for (unsigned i = 0; i < s.Len(); i++)
  {
    const wchar_t c = s[i];
    if (c >= 'a' && c <= 'z') lower = true;
    else if (c >= 'A' && c <= 'Z') upper = true;
    else if (c >= '0' && c <= '9') digit = true;
    else other = true;
    if ((unsigned)s.Find(c) == i)
      unique++;
  }
  pool = (lower ? 26 : 0) + (upper ? 26 : 0) + (digit ? 10 : 0) + (other ? 30 : 0);
  unsigned bitsPerChar = 0;
  for (unsigned v = pool; v > 1; v >>= 1)
    bitsPerChar++;
  // a letter that is there again adds little
  const unsigned bits = bitsPerChar * (unique + (s.Len() - unique) / 4);
  s.MakeLower_Ascii();
  if (bits < 40 || s.Find(L"password") >= 0 || s.Find(L"qwerty") >= 0 || s.Find(L"123456") >= 0)
    return 0;
  return bits < 56 ? 1 : bits < 72 ? 2 : 3;
}

UString SuggestPassword()
{
  // without the letters and digits that look alike
  static const char * const k = "abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  const unsigned num = (unsigned)strlen(k);
  UString s;
  HCRYPTPROV provider;
  if (!::CryptAcquireContextW(&provider, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT))
    return s;
  while (s.Len() < 16)
  {
    Byte b;
    if (!::CryptGenRandom(provider, 1, &b))
    {
      s.Empty();
      break;
    }
    // every letter as often as the others. None twice: a repeated one counts for less in PasswordStrength
    if (b < 256 - 256 % num && s.Find((wchar_t)k[b % num]) < 0)
      s.Add_Char(k[b % num]);
  }
  ::CryptReleaseContext(provider, 0);
  return s;
}

}
