// CompressSimple.cpp

#include "StdAfx.h"

#include <CommCtrl.h>

#include "../../../Windows/Registry.h"

#include "../GUI/CompressDialogRes.h"

#include "CompressSimple.h"
#include "Safety.h"
#include "Theme.h"
#include "Words.h"

using namespace NWindows;

namespace NSnug {

static LPCTSTR const kKeyPath = TEXT("Software\\SnugZip\\FM");
static LPCTSTR const kExpert = TEXT("CompressExpert");

static LPCTSTR const kCheck = TEXT("CompressCheck");

static const int kButtonId = 14700;
static const int kStrengthId = 14701;
static const int kSuggestId = 14702;
static const int kCheckId = 14703;

// the password group: it moves below the format
static const int kPassword[] = { IDT_PASSWORD_ENTER, IDE_COMPRESS_PASSWORD1,
    IDT_PASSWORD_REENTER, IDE_COMPRESS_PASSWORD2, IDX_PASSWORD_SHOW, IDX_COMPRESS_ENCRYPT_FILE_NAMES,
    kStrengthId, kSuggestId, kCheckId };

static const int kAlways[] = { IDT_COMPRESS_ARCHIVE_FOLDER, IDT_COMPRESS_ARCHIVE, IDC_COMPRESS_ARCHIVE,
    IDB_COMPRESS_SET_ARCHIVE, IDT_COMPRESS_FORMAT, IDC_COMPRESS_FORMAT, IDOK, IDCANCEL, IDHELP, kButtonId };

struct CControl { HWND Window; RECT Rect; };

struct CSimple
{
  bool Expert;
  bool Suggested;                 // "Suggest" has shown the password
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

static bool LoadFlag(LPCTSTR name)
{
  NRegistry::CKey key;
  UInt32 value = 0;
  if (key.Open(HKEY_CURRENT_USER, kKeyPath, KEY_READ) != ERROR_SUCCESS
      || key.GetValue_UInt32_IfOk(name, value) != ERROR_SUCCESS)
    value = 0;
  return value != 0;
}

static void SaveFlag(LPCTSTR name, bool value)
{
  NRegistry::CKey key;
  if (key.Create(HKEY_CURRENT_USER, kKeyPath) == ERROR_SUCCESS)
    key.SetValue(name, (UInt32)(value ? 1 : 0));
}

bool IsCheckAfterCompress() { return LoadFlag(kCheck); }

// what follows the other controls: the strength, and which new controls can be used
static void Update(HWND dialog)
{
  wchar_t password[256];
  ::GetDlgItemTextW(dialog, IDE_COMPRESS_PASSWORD1, password, Z7_ARRAY_SIZE(password));
  static const char * const kWords[] = { "Weak", "Fair", "Good", "Strong" };
  UString s;
  if (password[0])
    s = Tr(kWords[PasswordStrength(password)]);
  wchar_t old[64];
  ::GetDlgItemTextW(dialog, kStrengthId, old, Z7_ARRAY_SIZE(old));
  if (s != old)
    ::SetDlgItemTextW(dialog, kStrengthId, s);
  // no password for "tar"
  ::EnableWindow(::GetDlgItem(dialog, kSuggestId), ::IsWindowEnabled(::GetDlgItem(dialog, IDE_COMPRESS_PASSWORD1)));
  // "Delete files after compression" removes them at once, before a check could find a damaged archive
  const bool canCheck = ::IsDlgButtonChecked(dialog, IDX_COMPRESS_DEL) != BST_CHECKED;
  ::CheckDlgButton(dialog, kCheckId, canCheck && IsCheckAfterCompress() ? BST_CHECKED : BST_UNCHECKED);
  ::EnableWindow(::GetDlgItem(dialog, kCheckId), canCheck);
}

static void Suggest(HWND dialog)
{
  const UString password = SuggestPassword();
  if (password.IsEmpty())
    return;
  // it has to be seen, to be written down
  if (::IsDlgButtonChecked(dialog, IDX_PASSWORD_SHOW) != BST_CHECKED)
    ::SendMessageW(::GetDlgItem(dialog, IDX_PASSWORD_SHOW), BM_CLICK, 0, 0);
  ::SetDlgItemTextW(dialog, IDE_COMPRESS_PASSWORD1, password);
  ::SetDlgItemTextW(dialog, IDE_COMPRESS_PASSWORD2, password);
}

// a new control of this dialog, after "previous" for the keyboard
static HWND Add(HWND dialog, const wchar_t *type, const wchar_t *text, DWORD style, int id, HWND previous, const RECT &r)
{
  const HWND c = ::CreateWindowExW(0, type, text, WS_CHILD | WS_VISIBLE | style,
      r.left, r.top, r.right - r.left, r.bottom - r.top, dialog, (HMENU)(INT_PTR)id, NULL, NULL);
  ::SendMessageW(c, WM_SETFONT, (WPARAM)::SendMessageW(dialog, WM_GETFONT, 0, 0), FALSE);
  ::SetWindowPos(c, previous, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
  ThemeWindow(c);
  return c;
}

// the strength of the password, a button that suggests one, and "check afterwards"
static void AddControls(HWND dialog)
{
  const HWND label = ::GetDlgItem(dialog, IDT_PASSWORD_ENTER);
  const HWND show = ::GetDlgItem(dialog, IDX_PASSWORD_SHOW);
  const HWND names = ::GetDlgItem(dialog, IDX_COMPRESS_ENCRYPT_FILE_NAMES);

  RECT r = GetPlace(dialog, label);
  const int split = r.left + (r.right - r.left) * 2 / 3;
  Place(label, r.left, r.top, split - r.left, r.bottom - r.top);
  r.left = split;
  // before the label in the order: a screen reader names the password box after the text before it
  Add(dialog, L"STATIC", L"", SS_RIGHT, kStrengthId, ::GetWindow(label, GW_HWNDPREV), r);

  r = GetPlace(dialog, show);
  const int middle = r.left + (r.right - r.left) / 2;
  Place(show, r.left, r.top, middle - r.left, r.bottom - r.top);
  r.left = middle;
  r.top -= Scale(3);
  r.bottom += Scale(3);
  Add(dialog, L"BUTTON", Tr("Suggest"), WS_TABSTOP | BS_PUSHBUTTON, kSuggestId, show, r);

  r = GetPlace(dialog, names);
  const int height = r.bottom - r.top;
  r.top = r.bottom + Scale(20);
  r.bottom = r.top + height;
  Add(dialog, L"BUTTON", Tr("Check the archive afterwards"), WS_TABSTOP | BS_AUTOCHECKBOX, kCheckId, names, r);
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
      int top = r.top;
      if (id == IDX_COMPRESS_ENCRYPT_FILE_NAMES)
        top = show.bottom + Scale(6);
      else if (id == kCheckId)
        top = show.bottom + Scale(6) + (r.bottom - r.top) + Scale(8);
      const int y = top - first.top + format.bottom + gap;
      // two controls in one row share the width
      const int full = browse.right - label.left;
      int x = label.left, width = full;
      if (id == IDT_PASSWORD_ENTER)
        width = full * 2 / 3;
      else if (id == kStrengthId)
        x += full * 2 / 3, width = full - full * 2 / 3;
      else if (id == IDX_PASSWORD_SHOW)
        width = full / 2;
      else if (id == kSuggestId)
        x += full / 2, width = full - full / 2;
      Place(c, x, y, width, r.bottom - r.top);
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
  if (message == WM_COMMAND && LOWORD(wParam) == kSuggestId && HIWORD(wParam) == BN_CLICKED)
  {
    Suggest(hwnd);
    s->Suggested = true;
    return 0;
  }
  // 7-Zip remembers "Show Password". It must not stay on only because of "Suggest"
  if (message == WM_COMMAND && LOWORD(wParam) == IDOK && s->Suggested
      && ::IsDlgButtonChecked(hwnd, IDX_PASSWORD_SHOW) == BST_CHECKED)
  {
    wchar_t password[256];
    ::GetDlgItemTextW(hwnd, IDE_COMPRESS_PASSWORD1, password, Z7_ARRAY_SIZE(password));
    ::SetDlgItemTextW(hwnd, IDE_COMPRESS_PASSWORD2, password);
    ::SendMessageW(::GetDlgItem(hwnd, IDX_PASSWORD_SHOW), BM_CLICK, 0, 0);
  }
  if (message == WM_COMMAND && LOWORD(wParam) == kCheckId && HIWORD(wParam) == BN_CLICKED)
  {
    SaveFlag(kCheck, ::IsDlgButtonChecked(hwnd, kCheckId) == BST_CHECKED);
    return 0;
  }
  if (message == WM_COMMAND && LOWORD(wParam) == kButtonId && HIWORD(wParam) == BN_CLICKED)
  {
    s->Expert = !s->Expert;
    SaveFlag(kExpert, s->Expert);
    Apply(hwnd, *s);
    ::InvalidateRect(hwnd, NULL, TRUE);
    return 0;
  }
  const LRESULT res = ::DefSubclassProc(hwnd, message, wParam, lParam);
  // another format can show a hidden control again
  if (message == WM_COMMAND && !s->Expert)
    HideExpert(hwnd, *s);
  if (message == WM_COMMAND)
    Update(hwnd);
  return res;
}

void SimpleCompressDialog(HWND dialog)
{
  CSimple *s = new CSimple;
  s->Expert = LoadFlag(kExpert);
  s->Suggested = false;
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

  AddControls(dialog);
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
  Update(dialog);
}

}
