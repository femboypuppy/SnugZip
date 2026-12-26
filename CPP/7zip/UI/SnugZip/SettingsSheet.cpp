// SettingsSheet.cpp

#include "StdAfx.h"

#include "../../../Common/MyBuffer.h"

#include "SettingsSheet.h"
#include "Theme.h"
#include "resource.h"

using namespace NWindows;
using namespace NControl;

extern HINSTANCE g_hInstance;

namespace NSnug {

class CSettingsSheet Z7_final: public CModelessDialog
{
  const CObjectVector<CPageInfo> &_pages;
  const UString &_title;
  DLGPROC _pageProc;
  CRecordVector<HWND> _windows;  // NULL, if the page was not opened yet
  CRecordVector<bool> _changed;
  int _cur;
  HFONT _titleFont;

  bool LoadTemplate(unsigned index, CByteBuffer &buf, UString &caption) const;
  bool CreatePage(unsigned index);
  LONG_PTR Notify(unsigned index, UINT code, LPARAM lParam = 0) const;
  UString GetNavText(unsigned index) const;
  void SelectPage(unsigned index);
  bool ApplyAll(bool isOK);
  void UpdateApplyButton();
  void DrawNavItem(const DRAWITEMSTRUCT *dis);

  virtual bool OnInit() Z7_override;
  virtual bool OnMessage(UINT message, WPARAM wParam, LPARAM lParam) Z7_override;
  virtual bool OnCommand(unsigned code, unsigned itemID, LPARAM lParam) Z7_override;
  virtual void OnOK() Z7_override;
  virtual void OnCancel() Z7_override;
  virtual void OnHelp() Z7_override;
public:
  bool Finished;
  bool WasApplied;

  CSettingsSheet(const CObjectVector<CPageInfo> &pages, const UString &title, DLGPROC pageProc):
      _pages(pages), _title(title), _pageProc(pageProc), _cur(-1), _titleFont(NULL),
      Finished(false), WasApplied(false) {}
  ~CSettingsSheet() { if (_titleFont) ::DeleteObject(_titleFont); }

  bool OnKey(const MSG &msg);
};


/* The page templates are made for ::PropertySheet(): they have a caption, and they are disabled.
   The function changes a copy of the template. All pages use the old format (DLGTEMPLATE). */
bool CSettingsSheet::LoadTemplate(unsigned index, CByteBuffer &buf, UString &caption) const
{
  const HRSRC res = ::FindResourceW(g_hInstance, MAKEINTRESOURCEW(_pages[index].ID), MAKEINTRESOURCEW(5)); // RT_DIALOG
  if (!res)
    return false;
  const HGLOBAL mem = ::LoadResource(g_hInstance, res);
  const DWORD size = ::SizeofResource(g_hInstance, res);
  const void *data = mem ? ::LockResource(mem) : NULL;
  if (!data || size < sizeof(DLGTEMPLATE) + 3 * 2)
    return false;
  buf.CopyFrom((const Byte *)data, size);

  DLGTEMPLATE *t = (DLGTEMPLATE *)(void *)(Byte *)buf;
  t->style &= ~(DWORD)(WS_CAPTION | WS_DISABLED | WS_POPUP | WS_VISIBLE);
  t->style |= WS_CHILD | DS_CONTROL;
  t->dwExtendedStyle |= WS_EX_CONTROLPARENT;

  // menu (0), window class (0), caption
  const WORD *p = (const WORD *)(const void *)(t + 1);
  if (p[0] != 0 || p[1] != 0)
    return false;
  caption = (const wchar_t *)(const void *)(p + 2);
  return true;
}


bool CSettingsSheet::CreatePage(unsigned index)
{
  CByteBuffer buf;
  UString caption;
  if (!LoadTemplate(index, buf, caption))
    return false;
  PROPSHEETPAGE info; // the page procedure uses only lParam
  memset(&info, 0, sizeof(info));
  info.dwSize = sizeof(info);
  info.lParam = (LPARAM)_pages[index].Page;
  const HWND hwnd = ::CreateDialogIndirectParamW(g_hInstance,
      (LPCDLGTEMPLATEW)(const void *)(const Byte *)buf, *this, _pageProc, (LPARAM)&info);
  if (!hwnd)
    return false;
  _windows[index] = hwnd;
  RECT rect;
  GetClientRectOfItem(IDC_SNUG_PAGE, rect);
  // after the navigation list in the TAB order
  ::SetWindowPos(hwnd, GetItem(IDC_SNUG_PAGE), rect.left, rect.top,
      RECT_SIZE_X(rect), RECT_SIZE_Y(rect), SWP_NOACTIVATE);
  return true;
}


LONG_PTR CSettingsSheet::Notify(unsigned index, UINT code, LPARAM lParam) const
{
  const HWND hwnd = _windows[index];
  if (!hwnd)
    return 0;
  PSHNOTIFY n;
  n.hdr.hwndFrom = *this;
  n.hdr.idFrom = 0;
  n.hdr.code = code;
  n.lParam = lParam;
  ::SetWindowLongPtrW(hwnd, DWLP_MSGRESULT, 0);
  if (!::SendMessageW(hwnd, WM_NOTIFY, 0, (LPARAM)&n))
    return 0;
  return ::GetWindowLongPtrW(hwnd, DWLP_MSGRESULT);
}


UString CSettingsSheet::GetNavText(unsigned index) const
{
  UString s;
  const HWND nav = GetItem(IDC_SNUG_NAV);
  const LRESULT len = ::SendMessageW(nav, LB_GETTEXTLEN, index, 0);
  if (len > 0)
  {
    ::SendMessageW(nav, LB_GETTEXT, index, (LPARAM)s.GetBuf((unsigned)len));
    s.ReleaseBuf_SetEnd((unsigned)len);
  }
  return s;
}


void CSettingsSheet::SelectPage(unsigned index)
{
  if ((int)index == _cur)
    return;
  if (_cur >= 0 && Notify((unsigned)_cur, (UINT)PSN_KILLACTIVE) != 0)
    index = (unsigned)_cur; // the page has a wrong value
  else
  {
    if (!_windows[index] && !CreatePage(index))
      index = (unsigned)MyMax(_cur, 0);
    else
    {
      Notify(index, (UINT)PSN_SETACTIVE);
      if (_cur >= 0)
        ::ShowWindow(_windows[(unsigned)_cur], SW_HIDE);
      ::ShowWindow(_windows[index], SW_SHOW);
      _cur = (int)index;
    }
  }
  ::SendMessageW(GetItem(IDC_SNUG_NAV), LB_SETCURSEL, index, 0);
  SetItemText(IDT_SNUG_TITLE, GetNavText(index));
}


bool CSettingsSheet::OnInit()
{
  SetText(_title);
  const HWND nav = GetItem(IDC_SNUG_NAV);
  ::SendMessageW(nav, LB_SETITEMHEIGHT, 0, Scale(36));
  FOR_VECTOR (i, _pages)
  {
    UString caption = _pages[i].Title;
    if (caption.IsEmpty())
    {
      CByteBuffer buf;
      LoadTemplate(i, buf, caption);
    }
    ::SendMessageW(nav, LB_ADDSTRING, 0, (LPARAM)caption.Ptr());
    _windows.Add(NULL);
    _changed.Add(false);
  }

  LOGFONTW lf;
  if (::GetObjectW((HFONT)::SendMessageW(*this, WM_GETFONT, 0, 0), sizeof(lf), &lf))
  {
    lf.lfHeight = lf.lfHeight * 3 / 2;
    lf.lfWeight = FW_SEMIBOLD;
    _titleFont = ::CreateFontIndirectW(&lf);
    ::SendMessageW(GetItem(IDT_SNUG_TITLE), WM_SETFONT, (WPARAM)_titleFont, FALSE);
  }

  SelectPage(0);
  NormalizePosition();
  ::SetFocus(nav);
  return false; // we have set the focus
}


void CSettingsSheet::UpdateApplyButton()
{
  bool changed = false;
  FOR_VECTOR (i, _changed)
    if (_changed[i])
      changed = true;
  EnableItem(IDB_SNUG_APPLY, changed);
}


bool CSettingsSheet::ApplyAll(bool isOK)
{
  if (_cur >= 0 && Notify((unsigned)_cur, (UINT)PSN_KILLACTIVE) != 0)
    return false;
  FOR_VECTOR (i, _windows)
  {
    if (!_windows[i])
      continue;
    const LONG_PTR res = Notify(i, (UINT)PSN_APPLY, isOK);
    if (res == PSNRET_INVALID || res == PSNRET_INVALID_NOCHANGEPAGE)
    {
      if (res == PSNRET_INVALID)
        SelectPage(i);
      return false;
    }
    if (_changed[i])
      WasApplied = true;
    _changed[i] = false;
  }
  UpdateApplyButton();
  return true;
}


void CSettingsSheet::OnOK()
{
  if (ApplyAll(true))
    Finished = true;
}

void CSettingsSheet::OnCancel()
{
  FOR_VECTOR (i, _windows)
    Notify(i, (UINT)PSN_RESET);
  Finished = true;
}

void CSettingsSheet::OnHelp()
{
  if (_cur >= 0)
    Notify((unsigned)_cur, (UINT)PSN_HELP);
}


bool CSettingsSheet::OnCommand(unsigned code, unsigned itemID, LPARAM lParam)
{
  if (itemID == IDC_SNUG_NAV)
  {
    if (code == LBN_SELCHANGE)
    {
      const LRESULT index = ::SendMessageW(GetItem(IDC_SNUG_NAV), LB_GETCURSEL, 0, 0);
      if (index >= 0)
        SelectPage((unsigned)index);
    }
    return true;
  }
  if (itemID == IDB_SNUG_APPLY && code == BN_CLICKED)
  {
    ApplyAll(false);
    return true;
  }
  return CModelessDialog::OnCommand(code, itemID, lParam);
}


void CSettingsSheet::DrawNavItem(const DRAWITEMSTRUCT *dis)
{
  const CPalette &pal = Palette();
  const HDC dc = dis->hDC;
  FillRectColor(dc, dis->rcItem, pal.Field);
  if (dis->itemID == (UINT)-1)
    return;
  RECT rect = dis->rcItem;
  ::InflateRect(&rect, -Scale(4), -Scale(2));
  if (dis->itemState & ODS_SELECTED)
  {
    FillRoundRect(dc, rect, pal.Hover);
    RECT mark = rect;
    mark.right = mark.left + Scale(3);
    ::InflateRect(&mark, 0, -Scale(8));
    FillRectColor(dc, mark, pal.Accent);
  }
  RECT textRect = rect;
  textRect.left += Scale(12);
  ::SetBkMode(dc, TRANSPARENT);
  ::SetTextColor(dc, pal.Text);
  ::DrawTextW(dc, GetNavText(dis->itemID), -1, &textRect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
  if ((dis->itemState & ODS_FOCUS) && !(dis->itemState & ODS_NOFOCUSRECT))
    ::DrawFocusRect(dc, &rect);
}


bool CSettingsSheet::OnMessage(UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case PSM_CHANGED:
    case PSM_UNCHANGED:
      FOR_VECTOR (i, _windows)
        if (_windows[i] == (HWND)wParam)
          _changed[i] = (message == PSM_CHANGED);
      UpdateApplyButton();
      return true;
    case WM_DRAWITEM:
      if (wParam == IDC_SNUG_NAV)
      {
        DrawNavItem((const DRAWITEMSTRUCT *)lParam);
        return true;
      }
      break;
    case WM_CLOSE:
      OnCancel();
      return true;
  }
  return CModelessDialog::OnMessage(message, wParam, lParam);
}


// the keys of ::PropertySheet()
bool CSettingsSheet::OnKey(const MSG &msg)
{
  if (msg.message != WM_KEYDOWN)
    return false;
  if (msg.wParam == VK_F1)
  {
    OnHelp();
    return true;
  }
  if (::GetKeyState(VK_CONTROL) >= 0 || _cur < 0)
    return false;
  bool back;
  switch (msg.wParam)
  {
    case VK_TAB: back = ::GetKeyState(VK_SHIFT) < 0; break;
    case VK_PRIOR: back = true; break;
    case VK_NEXT: back = false; break;
    default: return false;
  }
  const unsigned num = _pages.Size();
  SelectPage(((unsigned)_cur + (back ? num - 1 : 1)) % num);
  return true;
}


INT_PTR SettingsSheet(const CObjectVector<CPageInfo> &pages,
    HWND parent, const UString &title, DLGPROC pageProc)
{
  CSettingsSheet sheet(pages, title, pageProc);
  if (!sheet.Create(IDD_SNUG_SETTINGS, parent))
    return -1;
  if (parent)
    ::EnableWindow(parent, FALSE);
  sheet.Show(SW_SHOW);

  MSG msg;
  while (!sheet.Finished)
  {
    const BOOL res = ::GetMessageW(&msg, NULL, 0, 0);
    if (res == 0)
      ::PostQuitMessage((int)msg.wParam); // for the main message loop
    if (res <= 0)
      break;
    if (sheet.OnKey(msg) || ::IsDialogMessageW(sheet, &msg))
      continue;
    ::TranslateMessage(&msg);
    ::DispatchMessageW(&msg);
  }

  if (parent)
    ::EnableWindow(parent, TRUE); // before Destroy(), to keep our window active
  sheet.Destroy();
  return sheet.WasApplied ? 1 : 0;
}

}
