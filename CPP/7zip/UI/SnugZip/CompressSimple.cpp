// CompressSimple.cpp

#include "StdAfx.h"

#include <CommCtrl.h>

#include "../../../Windows/Registry.h"

#include "../GUI/CompressDialogRes.h"

#include "CompressSimple.h"
#include "Theme.h"
#include "Words.h"

using namespace NWindows;

namespace NSnug {

static LPCTSTR const kKeyPath = TEXT("Software\\SnugZip\\FM");
static LPCTSTR const kExpert = TEXT("CompressExpert");

static const int kButtonId = 14700;

// the password group: it moves below the format
static const int kPassword[] = { IDT_PASSWORD_ENTER, IDE_COMPRESS_PASSWORD1,
    IDT_PASSWORD_REENTER, IDE_COMPRESS_PASSWORD2, IDX_PASSWORD_SHOW, IDX_COMPRESS_ENCRYPT_FILE_NAMES };

static const int kAlways[] = { IDT_COMPRESS_ARCHIVE_FOLDER, IDT_COMPRESS_ARCHIVE, IDC_COMPRESS_ARCHIVE,
    IDB_COMPRESS_SET_ARCHIVE, IDT_COMPRESS_FORMAT, IDC_COMPRESS_FORMAT, IDOK, IDCANCEL, IDHELP, kButtonId };

struct CControl { HWND Window; RECT Rect; };

struct CSimple
{
  bool Expert;
  CRecordVector<CControl> Moved;  // with the places of the full dialog
  CRecordVector<HWND> Hidden;
  int Width, Height;              // of the full window
};

static bool IsIn(int id, const int *ids, unsigned num)
{
  for (unsigned i = 0; i < num; i++)
    if (ids[i] == id)
      return true;
  return false;
}

static RECT GetPlace(HWND dialog, HWND window)
{
  RECT r;
  ::GetWindowRect(window, &r);
  ::MapWindowPoints(NULL, dialog, (POINT *)(void *)&r, 2);
  return r;
}

static void Place(HWND window, int x, int y, int width, int height)
{
  ::SetWindowPos(window, NULL, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

// hides what the simple dialog does not show. Upstream code can show some of it again
static void HideExpert(HWND dialog, CSimple &s)
{
  for (HWND c = ::GetWindow(dialog, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
  {
    const int id = ::GetDlgCtrlID(c);
    if (IsIn(id, kAlways, Z7_ARRAY_SIZE(kAlways)) || IsIn(id, kPassword, Z7_ARRAY_SIZE(kPassword))
        || !(::GetWindowLongPtr(c, GWL_STYLE) & WS_VISIBLE))
      continue;
    ::ShowWindow(c, SW_HIDE);
    s.Hidden.Add(c);
  }
}

static void Apply(HWND dialog, CSimple &s)
{
  ::SetDlgItemTextW(dialog, kButtonId, Tr(s.Expert ? "Fewer options" : "More options"));
  if (s.Expert)
  {
    FOR_VECTOR (i, s.Hidden)
      ::ShowWindow(s.Hidden[i], SW_SHOW);
    s.Hidden.Clear();
    FOR_VECTOR (i, s.Moved)
    {
      const RECT &r = s.Moved[i].Rect;
      Place(s.Moved[i].Window, r.left, r.top, r.right - r.left, r.bottom - r.top);
    }
    ::SetWindowPos(dialog, NULL, 0, 0, s.Width, s.Height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    return;
  }

  HideExpert(dialog, s);
  const RECT label = GetPlace(dialog, ::GetDlgItem(dialog, IDT_COMPRESS_FORMAT));
  const RECT format = GetPlace(dialog, ::GetDlgItem(dialog, IDC_COMPRESS_FORMAT));
  const RECT browse = GetPlace(dialog, ::GetDlgItem(dialog, IDB_COMPRESS_SET_ARCHIVE));
  RECT first = { 0, 0, 0, 0 };
  RECT show = { 0, 0, 0, 0 };
  FOR_VECTOR (i, s.Moved)
  {
    const int id = ::GetDlgCtrlID(s.Moved[i].Window);
    if (id == IDT_PASSWORD_ENTER)
      first = s.Moved[i].Rect;
    else if (id == IDX_PASSWORD_SHOW)
      show = s.Moved[i].Rect;
  }

  const int gap = Scale(12);
  int bottom = format.bottom;
  int oldTop = 0;
  FOR_VECTOR (i, s.Moved)
  {
    const HWND c = s.Moved[i].Window;
    const int id = ::GetDlgCtrlID(c);
    const RECT &r = s.Moved[i].Rect;
    if (IsIn(id, kPassword, Z7_ARRAY_SIZE(kPassword)))
    {
      // "Encrypt file names" comes right after "Show Password": the list between them is hidden
      const int top = (id == IDX_COMPRESS_ENCRYPT_FILE_NAMES) ? show.bottom + Scale(6) : r.top;
      const int y = top - first.top + format.bottom + gap;
      Place(c, label.left, y, browse.right - label.left, r.bottom - r.top);
      bottom = MyMax(bottom, y + (int)(r.bottom - r.top));
    }
    else if (id == IDOK)
      oldTop = r.top;
  }
  const int buttons = bottom + gap;
  FOR_VECTOR (i, s.Moved)
  {
    const HWND c = s.Moved[i].Window;
    const int id = ::GetDlgCtrlID(c);
    const RECT &r = s.Moved[i].Rect;
    if (id == IDOK || id == IDCANCEL || id == IDHELP || id == kButtonId)
      Place(c, r.left, buttons, r.right - r.left, r.bottom - r.top);
  }
  ::SetWindowPos(dialog, NULL, 0, 0, s.Width, s.Height - (oldTop - buttons), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static LRESULT CALLBACK DialogProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR data)
{
  CSimple *s = (CSimple *)data;
  if (message == WM_NCDESTROY)
  {
    ::RemoveWindowSubclass(hwnd, DialogProc, id);
    delete s;
    return ::DefSubclassProc(hwnd, message, wParam, lParam);
  }
  if (message == WM_COMMAND && LOWORD(wParam) == kButtonId && HIWORD(wParam) == BN_CLICKED)
  {
    s->Expert = !s->Expert;
    NRegistry::CKey key;
    if (key.Create(HKEY_CURRENT_USER, kKeyPath) == ERROR_SUCCESS)
      key.SetValue(kExpert, (UInt32)(s->Expert ? 1 : 0));
    Apply(hwnd, *s);
    ::InvalidateRect(hwnd, NULL, TRUE);
    return 0;
  }
  const LRESULT res = ::DefSubclassProc(hwnd, message, wParam, lParam);
  // another format can show a hidden control again
  if (message == WM_COMMAND && !s->Expert)
    HideExpert(hwnd, *s);
  return res;
}

void SimpleCompressDialog(HWND dialog)
{
  CSimple *s = new CSimple;
  {
    NRegistry::CKey key;
    UInt32 value = 0;
    if (key.Open(HKEY_CURRENT_USER, kKeyPath, KEY_READ) != ERROR_SUCCESS
        || key.GetValue_UInt32_IfOk(kExpert, value) != ERROR_SUCCESS)
      value = 0;
    s->Expert = value != 0;
  }
  RECT window;
  ::GetWindowRect(dialog, &window);
  s->Width = window.right - window.left;
  s->Height = window.bottom - window.top;

  const RECT ok = GetPlace(dialog, ::GetDlgItem(dialog, IDOK));
  const RECT label = GetPlace(dialog, ::GetDlgItem(dialog, IDT_COMPRESS_FORMAT));
  const HWND button = ::CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
      label.left, ok.top, Scale(120), ok.bottom - ok.top, dialog, (HMENU)(INT_PTR)kButtonId, NULL, NULL);
  ::SendMessageW(button, WM_SETFONT, (WPARAM)::SendMessageW(dialog, WM_GETFONT, 0, 0), FALSE);
  // for the keyboard: before "OK"
  ::SetWindowPos(button, ::GetWindow(::GetDlgItem(dialog, IDOK), GW_HWNDPREV), 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
  ThemeWindow(button);

  for (HWND c = ::GetWindow(dialog, GW_CHILD); c; c = ::GetWindow(c, GW_HWNDNEXT))
  {
    const int id = ::GetDlgCtrlID(c);
    if (IsIn(id, kPassword, Z7_ARRAY_SIZE(kPassword)) || id == IDOK || id == IDCANCEL || id == IDHELP || id == kButtonId)
    {
      CControl control;
      control.Window = c;
      control.Rect = GetPlace(dialog, c);
      s->Moved.Add(control);
    }
  }
  ::SetWindowSubclass(dialog, DialogProc, 1, (DWORD_PTR)s);
  Apply(dialog, *s);
}

}
