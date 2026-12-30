// UpdateCheck.cpp

#include "StdAfx.h"

#include <shellapi.h>
#include <winhttp.h>

#include "../../../Common/MyString.h"
#include "../../../Windows/Registry.h"

#include "SnugSettings.h"
#include "UpdateCheck.h"
#include "Version.h"

using namespace NWindows;

namespace NSnug {

static LPCTSTR const kKeyPath = TEXT("Software\\SnugZip\\FM");
static LPCTSTR const kDay = TEXT("UpdateDay");
static LPCTSTR const kSeen = TEXT("UpdateSeen");

unsigned GetLatestVersion()
{
  unsigned version = 0;
  const HINTERNET session = ::WinHttpOpen(L"SnugZip", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
      WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (!session)
    return 0;
  ::WinHttpSetTimeouts(session, 10000, 10000, 10000, 10000);
  const HINTERNET connection = ::WinHttpConnect(session, L"github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
  const HINTERNET request = !connection ? NULL : ::WinHttpOpenRequest(connection, L"HEAD",
      L"/femboypuppy/SnugZip/releases/latest", NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
  if (request)
  {
    // the address that it forwards to has the version
    DWORD feature = WINHTTP_DISABLE_REDIRECTS;
    wchar_t location[512];
    DWORD size = sizeof(location);
    if (::WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &feature, sizeof(feature))
        && ::WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
        && ::WinHttpReceiveResponse(request, NULL)
        && ::WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
            location, &size, WINHTTP_NO_HEADER_INDEX))
    {
      AString url;
      for (const wchar_t *p = location; *p != 0 && *p < 0x80; p++)
        url += (char)*p;
      version = VersionFromUrl(url);
    }
    ::WinHttpCloseHandle(request);
  }
  if (connection)
    ::WinHttpCloseHandle(connection);
  ::WinHttpCloseHandle(session);
  return version;
}

static DWORD WINAPI CheckThread(void *window)
{
  const unsigned version = GetLatestVersion();
  if (version > kThisVersion)
    ::PostMessage((HWND)window, kNewVersionMessage, version, 0);
  return 0;
}

void StartUpdateCheck(HWND window)
{
  CSnugSettings settings;
  settings.Load();
  if (!settings.Updates)
    return;
  FILETIME time;
  ::GetSystemTimeAsFileTime(&time);
  const UInt32 day = (UInt32)(((((UInt64)time.dwHighDateTime) << 32) | time.dwLowDateTime) / ((UInt64)10000000 * 60 * 60 * 24));
  NRegistry::CKey key;
  if (key.Create(HKEY_CURRENT_USER, kKeyPath) != ERROR_SUCCESS)
    return;
  UInt32 last;
  if (key.GetValue_UInt32_IfOk(kDay, last) == ERROR_SUCCESS && last == day)
    return;
  key.SetValue(kDay, day);
  const HANDLE thread = ::CreateThread(NULL, 0, CheckThread, window, 0, NULL);
  if (thread)
    ::CloseHandle(thread);
}

void ShowNewVersion(HWND window, unsigned version)
{
  NRegistry::CKey key;
  if (key.Create(HKEY_CURRENT_USER, kKeyPath) != ERROR_SUCCESS)
    return;
  // one question for each new version
  UInt32 seen;
  if (key.GetValue_UInt32_IfOk(kSeen, seen) == ERROR_SUCCESS && seen >= version)
    return;
  key.SetValue(kSeen, (UInt32)version);
  wchar_t text[256];
  ::wsprintfW(text, L"SnugZip %u.%u.%u is out. You have " SNUG_VERSION L".\n\nOpen the download page?",
      version >> 16, (version >> 8) & 0xFF, version & 0xFF);
  if (::MessageBoxW(window, text, L"SnugZip", MB_YESNO | MB_ICONINFORMATION) == IDYES)
    ::ShellExecuteW(window, NULL, L"" SNUG_URL L"/releases/latest", NULL, NULL, SW_SHOWNORMAL);
}

}
