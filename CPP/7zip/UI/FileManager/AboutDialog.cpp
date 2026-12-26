// AboutDialog.cpp
// Modified for SnugZip, 2026-12-26. See MODIFICATIONS.md

#include "StdAfx.h"

#include "../../../../C/CpuArch.h"

#include "../../MyVersion.h"

#include "../Common/LoadCodecs.h"

#include "../SnugZip/SnugZip.h"
#include "../SnugZip/Theme.h"
#include "../SnugZip/resource.h"

#include "AboutDialog.h"
#include "PropertyNameRes.h"

#include "HelpUtils.h"
#include "LangUtils.h"

#ifdef Z7_LANG
static const UInt32 kLangIDs[] =
{
  IDT_ABOUT_INFO
};
#endif

#define kHomePageURL TEXT("https://www.7-zip.org/")
#define kHelpTopic "start.htm"

extern CCodecs *g_CodecsObj;
extern HINSTANCE g_hInstance;

bool CAboutDialog::OnInit()
{
  #ifdef Z7_EXTERNAL_CODECS
  if (g_CodecsObj)
  {
    UString s;
    g_CodecsObj->GetCodecsErrorMessage(s);
    if (!s.IsEmpty())
      MessageBoxW(GetParent(), s, L"SnugZip", MB_ICONERROR);
  }
  #endif

  #ifdef Z7_LANG
  LangSetWindowText(*this, IDD_ABOUT);
  LangSetDlgItems(*this, kLangIDs, Z7_ARRAY_SIZE(kLangIDs));
  #endif
  SetItemText(IDT_ABOUT_VERSION, UString("SnugZip " SNUG_VERSION));
  SetItemText(IDT_ABOUT_DATE, UString("Based on 7-Zip " MY_VERSION_CPU ", " MY_DATE));
  
  _logo = (HICON)::LoadImage(g_hInstance, MAKEINTRESOURCE(IDI_LOGO), IMAGE_ICON, NSnug::Scale(48), NSnug::Scale(48), 0);
  SendItemMessage(IDC_SNUG_ABOUT_LOGO, STM_SETICON, (WPARAM)_logo, 0);

  NormalizePosition();
  return CModalDialog::OnInit();
}

void CAboutDialog::OnHelp()
{
  ShowHelpWindow(kHelpTopic);
}

bool CAboutDialog::OnButtonClicked(unsigned buttonID, HWND buttonHWND)
{
  LPCTSTR url;
  switch (buttonID)
  {
    case IDB_SNUG_ABOUT_WEB: url = TEXT(SNUG_URL); break;
    case IDB_ABOUT_HOMEPAGE: url = kHomePageURL; break;
    default:
      return CModalDialog::OnButtonClicked(buttonID, buttonHWND);
  }

  #ifdef UNDER_CE
  SHELLEXECUTEINFO s;
  memset(&s, 0, sizeof(s));
  s.cbSize = sizeof(s);
  s.lpFile = url;
  ::ShellExecuteEx(&s);
  #else
  ::ShellExecute(NULL, NULL, url, NULL, NULL, SW_SHOWNORMAL);
  #endif

  return true;
}
