// Theme.cpp

/* Windows has no documented dark mode for classic controls. This code uses the same way as
   other Win32 programs: the undocumented uxtheme ordinals and the "DarkMode_*" theme classes
   that File Explorer and Notepad use, and it draws the parts that these classes don't cover.
   If something is missing in some version of Windows, then the light mode is used. */

#include "StdAfx.h"

#include <uxtheme.h>
#include <vsstyle.h>

#include "../../../Common/Defs.h"
#include "../../../Common/MyString.h"

#include "SnugSettings.h"
#include "Theme.h"

extern HINSTANCE g_hInstance;

namespace NSnug {

#ifndef TBCDRF_USECDCOLORS // old MinGW
#define TBCDRF_USECDCOLORS  0x00800000
#endif

static const UINT_PTR kSubclassId = 0x534E5547;

#ifndef WM_UAHDRAWMENU
#define WM_UAHDRAWMENU      0x0091
#define WM_UAHDRAWMENUITEM  0x0092
#endif

struct UAHMENU { HMENU hmenu; HDC hdc; DWORD dwFlags; };
struct UAHMENUITEM { int iPosition; DWORD umim[2 * 4]; DWORD umpm[4 + 1]; };
struct UAHDRAWMENUITEM { DRAWITEMSTRUCT dis; UAHMENU um; UAHMENUITEM umi; };

enum { kAppMode_AllowDark = 1, kAppMode_ForceDark = 2, kAppMode_ForceLight = 3 };

typedef LONG (WINAPI *Func_RtlGetVersion)(OSVERSIONINFOW *);
typedef int  (WINAPI *Func_SetPreferredAppMode)(int mode);
typedef BOOL (WINAPI *Func_AllowDarkModeForWindow)(HWND hwnd, BOOL allow);
typedef void (WINAPI *Func_NoParams)();
typedef HRESULT (WINAPI *Func_DwmSetWindowAttribute)(HWND hwnd, DWORD attribute, LPCVOID value, DWORD size);
typedef HRESULT (WINAPI *Func_SetWindowTheme)(HWND hwnd, LPCWSTR app, LPCWSTR id);
typedef HTHEME  (WINAPI *Func_OpenThemeData)(HWND hwnd, LPCWSTR classes);
typedef HRESULT (WINAPI *Func_CloseThemeData)(HTHEME theme);
typedef HRESULT (WINAPI *Func_DrawThemeBackground)(HTHEME theme, HDC dc, int part, int state, LPCRECT rect, LPCRECT clip);
typedef HRESULT (WINAPI *Func_GetThemePartSize)(HTHEME theme, HDC dc, int part, int state, LPCRECT rect, int sizeType, SIZE *size);

static struct CApi
{
  bool DarkSupported;
  DWORD Build;
  Func_SetPreferredAppMode SetPreferredAppMode;
  Func_AllowDarkModeForWindow AllowDarkModeForWindow;
  Func_NoParams RefreshImmersiveColorPolicyState;
  Func_NoParams FlushMenuThemes;
  Func_DwmSetWindowAttribute DwmSetWindowAttribute;
  Func_SetWindowTheme SetWindowTheme;
  Func_OpenThemeData OpenThemeData;
  Func_CloseThemeData CloseThemeData;
  Func_DrawThemeBackground DrawThemeBackground;
  Func_GetThemePartSize GetThemePartSize;
} g_Api;

static const CPalette g_LightPalette =
{
  RGB(0xF3, 0xF3, 0xF3), RGB(0xFF, 0xFF, 0xFF), RGB(0xFF, 0xFF, 0xFF),
  RGB(0x1A, 0x1A, 0x1A), RGB(0x5F, 0x5F, 0x5F), RGB(0xDC, 0xDC, 0xDC),
  RGB(0xE5, 0xE5, 0xE5), RGB(0xDA, 0xDA, 0xDA), RGB(0x00, 0x5F, 0xB8), RGB(0xFF, 0xC0, 0xC0)
};

static const CPalette g_DarkPalette =
{
  RGB(0x20, 0x20, 0x20), RGB(0x19, 0x19, 0x19), RGB(0x2B, 0x2B, 0x2B),
  RGB(0xF0, 0xF0, 0xF0), RGB(0xA6, 0xA6, 0xA6), RGB(0x3D, 0x3D, 0x3D),
  RGB(0x33, 0x33, 0x33), RGB(0x2A, 0x2A, 0x2A), RGB(0x60, 0xCD, 0xFF), RGB(0x6E, 0x2F, 0x2F)
};

static const CPalette g_BlackPalette =
{
  RGB(0x00, 0x00, 0x00), RGB(0x00, 0x00, 0x00), RGB(0x16, 0x16, 0x16),
  RGB(0xF0, 0xF0, 0xF0), RGB(0xA6, 0xA6, 0xA6), RGB(0x33, 0x33, 0x33),
  RGB(0x22, 0x22, 0x22), RGB(0x2C, 0x2C, 0x2C), RGB(0x60, 0xCD, 0xFF), RGB(0x6E, 0x2F, 0x2F)
};

// blue, green, orange, purple, red, pink
static const COLORREF kAccents[kNumAccents] =
{
  RGB(0x2D, 0x7D, 0xD2), RGB(0x2E, 0x8B, 0x57), RGB(0xD9, 0x73, 0x0D),
  RGB(0x82, 0x50, 0xDF), RGB(0xD1, 0x34, 0x4B), RGB(0xC7, 0x3E, 0x8A)
};

static bool g_WasInit = false;
static unsigned g_Theme = 0;
static unsigned g_Accent = 0; // 0: none chosen
static bool g_Dark = false;
static bool g_HighContrast = false;
static CPalette g_Palette = g_LightPalette;
static HBRUSH g_ChromeBrush = NULL;
static HBRUSH g_FieldBrush = NULL;
static HBRUSH g_SurfaceBrush = NULL;


static void LoadApi()
{
  const Func_RtlGetVersion getVersion = Z7_GET_PROC_ADDRESS(
      Func_RtlGetVersion, ::GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
  OSVERSIONINFOW vi;
  memset(&vi, 0, sizeof(vi));
  vi.dwOSVersionInfoSize = sizeof(vi);
  if (getVersion && getVersion(&vi) == 0)
    g_Api.Build = vi.dwMajorVersion >= 10 ? vi.dwBuildNumber : 0;

  // both files are in "KnownDLLs", or they are already loaded by comctl32.dll
  const HMODULE ux = ::LoadLibraryW(L"uxtheme.dll");
  const HMODULE dwm = ::LoadLibraryW(L"dwmapi.dll");
  if (ux)
  {
    #define LOAD_UX(name)  g_Api.name = Z7_GET_PROC_ADDRESS(Func_ ## name, ux, #name);
    LOAD_UX(SetWindowTheme)
    LOAD_UX(OpenThemeData)
    LOAD_UX(CloseThemeData)
    LOAD_UX(DrawThemeBackground)
    LOAD_UX(GetThemePartSize)
    if (g_Api.Build >= 17763)
    {
      g_Api.RefreshImmersiveColorPolicyState = Z7_GET_PROC_ADDRESS(Func_NoParams, ux, MAKEINTRESOURCEA(104));
      g_Api.AllowDarkModeForWindow = Z7_GET_PROC_ADDRESS(Func_AllowDarkModeForWindow, ux, MAKEINTRESOURCEA(133));
      // in build 17763 it was AllowDarkModeForApp(bool): kAppMode_AllowDark and kAppMode_ForceDark mean "true" there
      g_Api.SetPreferredAppMode = Z7_GET_PROC_ADDRESS(Func_SetPreferredAppMode, ux, MAKEINTRESOURCEA(135));
      g_Api.FlushMenuThemes = Z7_GET_PROC_ADDRESS(Func_NoParams, ux, MAKEINTRESOURCEA(136));
    }
  }
  if (dwm)
    g_Api.DwmSetWindowAttribute = Z7_GET_PROC_ADDRESS(Func_DwmSetWindowAttribute, dwm, "DwmSetWindowAttribute");
  g_Api.DarkSupported = g_Api.Build >= 17763 && g_Api.SetWindowTheme;
}


static bool IsHighContrast()
{
  HIGHCONTRASTW hc;
  memset(&hc, 0, sizeof(hc));
  hc.cbSize = sizeof(hc);
  return ::SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0)
      && (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
}

static bool IsSystemDark()
{
  DWORD value = 1;
  DWORD size = sizeof(value);
  HKEY key;
  if (::RegOpenKeyExW(HKEY_CURRENT_USER,
      L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_READ, &key) != ERROR_SUCCESS)
    return false;
  DWORD type;
  if (::RegQueryValueExW(key, L"AppsUseLightTheme", NULL, &type, (LPBYTE)&value, &size) != ERROR_SUCCESS
      || type != REG_DWORD)
    value = 1;
  ::RegCloseKey(key);
  return value == 0;
}


static void ReplaceBrush(HBRUSH &brush, COLORREF color)
{
  // Old brushes are not deleted: a window could still use them. The theme is changed rarely.
  brush = ::CreateSolidBrush(color);
}

bool IsWine()
{
  static const bool isWine = ::GetProcAddress(::GetModuleHandleW(L"ntdll.dll"), "wine_get_version") != NULL;
  return isWine;
}

// On Linux, Wine draws menus, buttons, scroll bars and column titles with the system colors.
// They belong only to the Wine folder of SnugZip (packaging/linux/snugzip).
static void SetWineColors()
{
  if (!IsWine())
    return;
  const CPalette &p = g_Palette;
  const struct { int Index; COLORREF Color; } items[] =
  {
    { COLOR_BTNFACE, p.Chrome }, { COLOR_3DLIGHT, p.Chrome }, { COLOR_MENU, p.Chrome }, { COLOR_MENUBAR, p.Chrome },
    { COLOR_BTNHIGHLIGHT, p.Border }, { COLOR_BTNSHADOW, p.Border }, { COLOR_3DDKSHADOW, p.Border }, { COLOR_WINDOWFRAME, p.Border },
    { COLOR_WINDOW, p.Field }, { COLOR_INFOBK, p.Field }, { COLOR_SCROLLBAR, p.Field },
    { COLOR_WINDOWTEXT, p.Text }, { COLOR_BTNTEXT, p.Text }, { COLOR_MENUTEXT, p.Text }, { COLOR_INFOTEXT, p.Text },
    { COLOR_GRAYTEXT, RGB(0x80, 0x80, 0x80) },
    { COLOR_HIGHLIGHT, RGB(0x00, 0x5F, 0xB8) }, { COLOR_MENUHILIGHT, RGB(0x00, 0x5F, 0xB8) }, { COLOR_HIGHLIGHTTEXT, RGB(0xFF, 0xFF, 0xFF) }
  };
  int indexes[Z7_ARRAY_SIZE(items)];
  COLORREF colors[Z7_ARRAY_SIZE(items)];
  bool changed = false;
  for (unsigned i = 0; i < Z7_ARRAY_SIZE(items); i++)
  {
    indexes[i] = items[i].Index;
    colors[i] = items[i].Color;
    if (::GetSysColor(indexes[i]) != colors[i])
      changed = true;
  }
  if (!changed)
    return;
  ::SetSysColors((int)Z7_ARRAY_SIZE(items), indexes, colors);
  // The common controls of Wine read the colors only once. A toolbar reads them again for all controls
  const HWND toolbar = ::CreateWindowExW(0, TOOLBARCLASSNAMEW, NULL, 0, 0, 0, 0, 0, NULL, NULL, NULL, NULL);
  if (toolbar)
  {
    ::SendMessageW(toolbar, WM_SYSCOLORCHANGE, 0, 0);
    ::DestroyWindow(toolbar);
  }
}

// returns true, if the colors were changed
static bool LoadColors()
{
  if (!g_WasInit)
    LoadApi();

  const bool highContrast = IsHighContrast();
  CSnugSettings settings;
  settings.Load();
  const unsigned theme = settings.Theme;
  const bool dark = g_Api.DarkSupported && !highContrast
      && (theme == kTheme_Dark || theme == kTheme_Black || (theme == kTheme_System && IsSystemDark()));

  if (g_WasInit && dark == g_Dark && !highContrast && !g_HighContrast
      && theme == g_Theme && settings.Accent == g_Accent)
    return false;
  g_Theme = theme;
  g_Accent = settings.Accent;
  g_WasInit = true;
  g_Dark = dark;
  g_HighContrast = highContrast;

  if (highContrast)
  {
    CPalette &p = g_Palette;
    p.Chrome = p.Hover = p.Pressed = ::GetSysColor(COLOR_BTNFACE);
    p.Surface = p.Field = ::GetSysColor(COLOR_WINDOW);
    p.Text = p.Border = ::GetSysColor(COLOR_WINDOWTEXT);
    p.TextDim = ::GetSysColor(COLOR_WINDOWTEXT);
    p.Accent = p.Marked = ::GetSysColor(COLOR_HIGHLIGHT);
  }
  else
  {
    g_Palette = !dark ? g_LightPalette : theme == kTheme_Black ? g_BlackPalette : g_DarkPalette;
    if (g_Accent != 0)
      g_Palette.Accent = kAccents[g_Accent - 1];
  }

  ReplaceBrush(g_ChromeBrush, g_Palette.Chrome);
  ReplaceBrush(g_FieldBrush, g_Palette.Field);
  ReplaceBrush(g_SurfaceBrush, g_Palette.Surface);
  if (!highContrast)
    SetWineColors();

  // popup menus and system file dialogs
  if (g_Api.SetPreferredAppMode)
    g_Api.SetPreferredAppMode(
        dark ? kAppMode_ForceDark :
        g_Api.Build < 18362 ? 0 : kAppMode_ForceLight);
  if (g_Api.RefreshImmersiveColorPolicyState)
    g_Api.RefreshImmersiveColorPolicyState();
  if (g_Api.FlushMenuThemes)
    g_Api.FlushMenuThemes();
  return true;
}

static void Init()
{
  if (!g_WasInit)
    LoadColors();
}

bool IsDark() { Init(); return g_Dark; }
bool HasAccent() { Init(); return g_Accent != 0 && !g_HighContrast; }
const CPalette &Palette() { Init(); return g_Palette; }

int Scale(int size96)
{
  static int dpi = 0;
  if (dpi == 0)
  {
    const HDC dc = ::GetDC(NULL);
    dpi = ::GetDeviceCaps(dc, LOGPIXELSX);
    ::ReleaseDC(NULL, dc);
    if (dpi <= 0)
      dpi = 96;
  }
  return ::MulDiv(size96, dpi, 96);
}

void FillRectColor(HDC dc, const RECT &rect, COLORREF color)
{
  const COLORREF old = ::SetBkColor(dc, color);
  ::ExtTextOutW(dc, 0, 0, ETO_OPAQUE, &rect, NULL, 0, NULL);
  ::SetBkColor(dc, old);
}

void FillRoundRect(HDC dc, const RECT &rect, COLORREF color)
{
  const HBRUSH brush = ::CreateSolidBrush(color);
  const HPEN pen = ::CreatePen(PS_SOLID, 1, color);
  const HGDIOBJ oldBrush = ::SelectObject(dc, brush);
  const HGDIOBJ oldPen = ::SelectObject(dc, pen);
  const int r = Scale(8);
  ::RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, r, r);
  ::SelectObject(dc, oldPen);
  ::SelectObject(dc, oldBrush);
  ::DeleteObject(pen);
  ::DeleteObject(brush);
}

HICON LoadThemeIcon(UINT lightIconID, int size)
{
  return (HICON)::LoadImageW(g_hInstance,
      MAKEINTRESOURCEW(lightIconID + (IsDark() ? 1 : 0)), IMAGE_ICON, size, size, 0);
}


static bool IsClass(HWND hwnd, const wchar_t *name)
{
  wchar_t s[64];
  const int len = ::GetClassNameW(hwnd, s, Z7_ARRAY_SIZE(s));
  return len > 0 && StringsAreEqualNoCase(s, name);
}

static void SetTheme(HWND hwnd, const wchar_t *darkName, const wchar_t *lightName = NULL)
{
  if (!g_Api.SetWindowTheme)
    return;
  if (g_Api.AllowDarkModeForWindow)
    g_Api.AllowDarkModeForWindow(hwnd, g_Dark);
  g_Api.SetWindowTheme(hwnd, g_Dark ? darkName : lightName, NULL);
}

static void SetTitleBar(HWND hwnd)
{
  if (!g_Api.DwmSetWindowAttribute || !g_Api.DarkSupported)
    return;
  if (g_Api.AllowDarkModeForWindow)
    g_Api.AllowDarkModeForWindow(hwnd, g_Dark);
  const BOOL value = g_Dark;
  // DWMWA_USE_IMMERSIVE_DARK_MODE was 19 before build 18985
  g_Api.DwmSetWindowAttribute(hwnd, g_Api.Build >= 18985 ? 20 : 19, &value, sizeof(value));
}

static UString GetText(HWND hwnd)
{
  UString s;
  const int len = ::GetWindowTextLengthW(hwnd);
  if (len > 0)
  {
    ::GetWindowTextW(hwnd, s.GetBuf((unsigned)len + 1), len + 1);
    s.ReleaseBuf_CalcLen((unsigned)len + 1);
  }
  return s;
}

static HGDIOBJ SelectWindowFont(HWND hwnd, HDC dc)
{
  HGDIOBJ font = (HGDIOBJ)::SendMessageW(hwnd, WM_GETFONT, 0, 0);
  if (!font)
    font = ::GetStockObject(DEFAULT_GUI_FONT);
  return ::SelectObject(dc, font);
}


// ---------- buttons ----------

static bool IsCheckOrRadio(HWND hwnd, bool &isRadio)
{
  const LONG_PTR style = ::GetWindowLongPtrW(hwnd, GWL_STYLE);
  if (style & BS_PUSHLIKE)
    return false;
  switch (style & BS_TYPEMASK)
  {
    case BS_RADIOBUTTON:
    case BS_AUTORADIOBUTTON:
      isRadio = true;
      return true;
    case BS_CHECKBOX:
    case BS_AUTOCHECKBOX:
    case BS_3STATE:
    case BS_AUTO3STATE:
      isRadio = false;
      return true;
  }
  return false;
}

// The dark theme draws a right glyph, but it draws the text in black.
static LRESULT DrawCheckOrRadio(const NMCUSTOMDRAW *draw, bool isRadio)
{
  if (draw->dwDrawStage != CDDS_PREPAINT)
    return CDRF_DODEFAULT;
  const HWND hwnd = draw->hdr.hwndFrom;
  const HTHEME theme = g_Api.OpenThemeData ? g_Api.OpenThemeData(hwnd, L"Button") : NULL;
  if (!theme)
    return CDRF_DODEFAULT;

  const HDC dc = draw->hdc;
  RECT rect = draw->rc;
  const LONG_PTR style = ::GetWindowLongPtrW(hwnd, GWL_STYLE);
  const bool disabled = !::IsWindowEnabled(hwnd);

  int state = 1; // *_UNCHECKEDNORMAL
  if (disabled)
    state = 4;
  else if (draw->uItemState & CDIS_SELECTED)
    state = 3;
  else if (draw->uItemState & CDIS_HOT)
    state = 2;
  state += 4 * (int)::SendMessageW(hwnd, BM_GETCHECK, 0, 0);

  const int part = isRadio ? BP_RADIOBUTTON : BP_CHECKBOX;
  SIZE size = { Scale(13), Scale(13) };
  g_Api.GetThemePartSize(theme, dc, part, state, NULL, 1 /* TS_TRUE */, &size);

  const HGDIOBJ oldFont = SelectWindowFont(hwnd, dc);
  TEXTMETRICW tm;
  ::GetTextMetricsW(dc, &tm);

  const bool multiline = (style & BS_MULTILINE) != 0;
  RECT glyph = rect;
  glyph.top += multiline ? MyMax((int)(tm.tmHeight - size.cy) / 2, 0) : (int)(rect.bottom - rect.top - size.cy) / 2;
  glyph.bottom = glyph.top + size.cy;
  glyph.right = glyph.left + size.cx;
  g_Api.DrawThemeBackground(theme, dc, part, state, &glyph, NULL);
  g_Api.CloseThemeData(theme);

  rect.left = glyph.right + Scale(4);
  const LRESULT uiState = ::SendMessageW(hwnd, WM_QUERYUISTATE, 0, 0);
  UINT flags = multiline ? DT_WORDBREAK : (DT_SINGLELINE | DT_VCENTER);
  if (uiState & UISF_HIDEACCEL)
    flags |= DT_HIDEPREFIX;
  const UString s = GetText(hwnd);
  ::SetBkMode(dc, TRANSPARENT);
  ::SetTextColor(dc, disabled ? RGB(0x78, 0x78, 0x78) : g_Palette.Text);
  ::DrawTextW(dc, s, -1, &rect, flags);
  if ((draw->uItemState & CDIS_FOCUS) && !(uiState & UISF_HIDEFOCUS))
  {
    ::DrawTextW(dc, s, -1, &rect, (flags & ~(UINT)DT_VCENTER) | DT_CALCRECT);
    if (!multiline)
      ::OffsetRect(&rect, 0, (draw->rc.bottom - draw->rc.top - (rect.bottom - rect.top)) / 2);
    ::InflateRect(&rect, 1, 0);
    ::DrawFocusRect(dc, &rect);
  }
  ::SelectObject(dc, oldFont);
  return CDRF_SKIPDEFAULT;
}

static LRESULT CALLBACK GroupBoxProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
{
  if (g_Dark)
  {
    if (message == WM_ERASEBKGND)
      return TRUE;
    if (message == WM_PAINT)
    {
      PAINTSTRUCT ps;
      const HDC dc = ::BeginPaint(hwnd, &ps);
      RECT rect;
      ::GetClientRect(hwnd, &rect);
      const HGDIOBJ oldFont = SelectWindowFont(hwnd, dc);
      const UString s = GetText(hwnd);
      RECT textRect = rect;
      ::DrawTextW(dc, s, -1, &textRect, DT_SINGLELINE | DT_CALCRECT);
      const int textHeight = textRect.bottom - textRect.top;
      ::OffsetRect(&textRect, Scale(8), 0);

      RECT frame = rect;
      frame.top += textHeight / 2;
      const HBRUSH brush = ::CreateSolidBrush(g_Palette.Border);
      ::FrameRect(dc, &frame, brush);
      ::DeleteObject(brush);
      if (!s.IsEmpty())
      {
        RECT back = textRect;
        ::InflateRect(&back, Scale(3), 0);
        FillRectColor(dc, back, g_Palette.Chrome);
        ::SetBkMode(dc, TRANSPARENT);
        ::SetTextColor(dc, ::IsWindowEnabled(hwnd) ? g_Palette.Text : g_Palette.TextDim);
        ::DrawTextW(dc, s, -1, &textRect, DT_SINGLELINE | DT_NOCLIP);
      }
      ::SelectObject(dc, oldFont);
      ::EndPaint(hwnd, &ps);
      return 0;
    }
  }
  if (message == WM_NCDESTROY)
    ::RemoveWindowSubclass(hwnd, GroupBoxProc, kSubclassId);
  return ::DefSubclassProc(hwnd, message, wParam, lParam);
}


// ---------- WM_CTLCOLOR* ----------

static bool OnCtlColor(UINT message, WPARAM wParam, LPARAM lParam, LRESULT &result)
{
  if (!g_Dark)
    return false;
  const HDC dc = (HDC)wParam;
  switch (message)
  {
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
      ::SetTextColor(dc, g_Palette.Text);
      ::SetBkColor(dc, g_Palette.Field);
      result = (LRESULT)g_FieldBrush;
      return true;
    case WM_CTLCOLORSTATIC: // also disabled and read-only edit boxes
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORBTN:
      ::SetTextColor(dc, ::IsWindowEnabled((HWND)lParam) ? g_Palette.Text : g_Palette.TextDim);
      ::SetBkColor(dc, g_Palette.Chrome);
      result = (LRESULT)g_ChromeBrush;
      return true;
  }
  return false;
}


// ---------- list view ----------

static LRESULT CALLBACK ListViewProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
{
  if (message == WM_NOTIFY && g_Dark)
  {
    const NMHDR *header = (const NMHDR *)lParam;
    if (header->code == (UINT)NM_CUSTOMDRAW && header->hwndFrom == (HWND)::SendMessageW(hwnd, LVM_GETHEADER, 0, 0))
    {
      const NMCUSTOMDRAW *draw = (const NMCUSTOMDRAW *)lParam;
      if (draw->dwDrawStage == CDDS_PREPAINT)
        return CDRF_NOTIFYITEMDRAW;
      if (draw->dwDrawStage == CDDS_ITEMPREPAINT)
      {
        ::SetTextColor(draw->hdc, g_Palette.Text);
        return CDRF_DODEFAULT;
      }
    }
  }
  {
    LRESULT result;
    if (message == WM_CTLCOLOREDIT && OnCtlColor(message, wParam, lParam, result)) // label edit
      return result;
  }
  if (message == WM_NCDESTROY)
    ::RemoveWindowSubclass(hwnd, ListViewProc, kSubclassId);
  return ::DefSubclassProc(hwnd, message, wParam, lParam);
}

static void ThemeListView(HWND hwnd)
{
  SetTheme(hwnd, L"DarkMode_Explorer", L"Explorer");
  const HWND header = (HWND)::SendMessageW(hwnd, LVM_GETHEADER, 0, 0);
  if (header)
    SetTheme(header, L"DarkMode_ItemsView");
  const COLORREF back = g_Dark ? g_Palette.Surface : ::GetSysColor(COLOR_WINDOW);
  ::SendMessageW(hwnd, LVM_SETBKCOLOR, 0, (LPARAM)back);
  ::SendMessageW(hwnd, LVM_SETTEXTBKCOLOR, 0, (LPARAM)back);
  ::SendMessageW(hwnd, LVM_SETTEXTCOLOR, 0, (LPARAM)(g_Dark ? g_Palette.Text : ::GetSysColor(COLOR_WINDOWTEXT)));
  const HWND tips = (HWND)::SendMessageW(hwnd, LVM_GETTOOLTIPS, 0, 0);
  if (tips)
    SetTheme(tips, L"DarkMode_Explorer");
  ::SetWindowSubclass(hwnd, ListViewProc, kSubclassId, 0);
}


// ---------- status bar ----------

static LRESULT CALLBACK StatusBarProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
{
  if (!g_HighContrast)
  {
    if (message == WM_ERASEBKGND)
      return TRUE;
    if (message == WM_PAINT)
    {
      PAINTSTRUCT ps;
      const HDC dc = ::BeginPaint(hwnd, &ps);
      RECT client;
      ::GetClientRect(hwnd, &client);
      FillRectColor(dc, client, g_Palette.Chrome);
      const HGDIOBJ oldFont = SelectWindowFont(hwnd, dc);
      ::SetBkMode(dc, TRANSPARENT);
      ::SetTextColor(dc, g_Palette.Text);
      const unsigned numParts = (unsigned)::SendMessageW(hwnd, SB_GETPARTS, 0, 0);
      for (unsigned i = 0; i < numParts; i++)
      {
        RECT rect;
        if (!::SendMessageW(hwnd, SB_GETRECT, i, (LPARAM)&rect))
          continue;
        const unsigned len = LOWORD(::SendMessageW(hwnd, SB_GETTEXTLENGTHW, i, 0));
        UString s;
        ::SendMessageW(hwnd, SB_GETTEXTW, i, (LPARAM)s.GetBuf(len + 1));
        s.ReleaseBuf_CalcLen(len + 1);
        rect.left += Scale(6);
        ::DrawTextW(dc, s, -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
      }
      ::SelectObject(dc, oldFont);
      ::EndPaint(hwnd, &ps);
      return 0;
    }
  }
  if (message == WM_NCDESTROY)
    ::RemoveWindowSubclass(hwnd, StatusBarProc, kSubclassId);
  return ::DefSubclassProc(hwnd, message, wParam, lParam);
}


// ---------- combo box with icons ----------

static void DrawComboBoxExItem(HWND hwnd, const DRAWITEMSTRUCT *dis)
{
  // ODS_COMBOBOXEDIT: that part is covered by the edit control, but the icon is visible there
  const bool isEdit = (dis->itemState & ODS_COMBOBOXEDIT) != 0;
  const bool selected = (dis->itemState & ODS_SELECTED) != 0 && !isEdit;
  FillRectColor(dis->hDC, dis->rcItem, selected ? g_Palette.Border : g_Palette.Field);

  wchar_t text[1 << 10];
  text[0] = 0;
  COMBOBOXEXITEMW item;
  memset(&item, 0, sizeof(item));
  item.mask = CBEIF_TEXT | CBEIF_IMAGE | CBEIF_INDENT;
  item.iItem = isEdit ? -1 : (INT_PTR)(int)dis->itemID;
  item.pszText = text;
  item.cchTextMax = Z7_ARRAY_SIZE(text) - 1;
  if (!::SendMessageW(hwnd, CBEM_GETITEMW, 0, (LPARAM)&item))
    return;

  RECT rect = dis->rcItem;
  rect.left += Scale(3);
  if (!isEdit)
    rect.left += item.iIndent * Scale(10);
  const HIMAGELIST images = (HIMAGELIST)::SendMessageW(hwnd, CBEM_GETIMAGELIST, 0, 0);
  int cx, cy;
  if (images && ImageList_GetIconSize(images, &cx, &cy))
  {
    if (item.iImage >= 0)
      ImageList_Draw(images, item.iImage, dis->hDC, rect.left, rect.top + (rect.bottom - rect.top - cy) / 2, ILD_TRANSPARENT);
    rect.left += cx + Scale(4);
  }
  if (isEdit)
    return;
  ::SetBkMode(dis->hDC, TRANSPARENT);
  ::SetTextColor(dis->hDC, g_Palette.Text);
  ::DrawTextW(dis->hDC, text, -1, &rect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
}

static LRESULT CALLBACK ComboBoxExProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
{
  LRESULT result;
  if (OnCtlColor(message, wParam, lParam, result))
    return result;
  if (message == WM_DRAWITEM && g_Dark)
  {
    DrawComboBoxExItem(hwnd, (const DRAWITEMSTRUCT *)lParam);
    return TRUE;
  }
  if (message == WM_NCDESTROY)
    ::RemoveWindowSubclass(hwnd, ComboBoxExProc, kSubclassId);
  return ::DefSubclassProc(hwnd, message, wParam, lParam);
}

static void ThemeComboBox(HWND hwnd)
{
  SetTheme(hwnd, L"DarkMode_CFD");
  COMBOBOXINFO info;
  memset(&info, 0, sizeof(info));
  info.cbSize = sizeof(info);
  if (::GetComboBoxInfo(hwnd, &info) && info.hwndList)
    SetTheme(info.hwndList, L"DarkMode_Explorer");
}


// ---------- dialogs ----------

static bool IsMessageBox(HWND hwnd)
{
  return (HMODULE)::GetWindowLongPtrW(hwnd, GWLP_HINSTANCE) == ::GetModuleHandleW(L"user32.dll");
}

static LRESULT CALLBACK DialogProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR isMessageBox)
{
  LRESULT result;
  if (OnCtlColor(message, wParam, lParam, result))
    return result;
  switch (message)
  {
    case WM_SETTINGCHANGE:
      OnSettingChange(lParam);
      break;
    case WM_ERASEBKGND:
      if (g_Dark)
      {
        RECT rect;
        ::GetClientRect(hwnd, &rect);
        FillRectColor((HDC)wParam, rect, g_Palette.Chrome);
        return TRUE;
      }
      break;
    case WM_PAINT:
      // message box paints the white area over the background
      if (g_Dark && isMessageBox)
      {
        PAINTSTRUCT ps;
        ::BeginPaint(hwnd, &ps);
        ::EndPaint(hwnd, &ps);
        return 0;
      }
      break;
    case WM_NOTIFY:
      if (g_Dark)
      {
        const NMHDR *header = (const NMHDR *)lParam;
        bool isRadio;
        if (header->code == (UINT)NM_CUSTOMDRAW
            && IsClass(header->hwndFrom, L"Button")
            && IsCheckOrRadio(header->hwndFrom, isRadio))
          return DrawCheckOrRadio((const NMCUSTOMDRAW *)lParam, isRadio);
      }
      break;
    case WM_NCDESTROY:
      ::RemoveWindowSubclass(hwnd, DialogProc, kSubclassId);
      break;
  }
  return ::DefSubclassProc(hwnd, message, wParam, lParam);
}


static void ThemeControl(HWND hwnd)
{
  if (IsClass(hwnd, L"Button"))
  {
    SetTheme(hwnd, L"DarkMode_Explorer");
    if ((::GetWindowLongPtrW(hwnd, GWL_STYLE) & BS_TYPEMASK) == BS_GROUPBOX)
      ::SetWindowSubclass(hwnd, GroupBoxProc, kSubclassId, 0);
  }
  else if (IsClass(hwnd, L"Edit"))
  {
    // the class with a right border has no dark scroll bar
    const bool multiline = (::GetWindowLongPtrW(hwnd, GWL_STYLE) & (WS_VSCROLL | WS_HSCROLL)) != 0;
    SetTheme(hwnd, multiline ? L"DarkMode_Explorer" : L"DarkMode_CFD");
  }
  else if (IsClass(hwnd, L"ComboBox"))
    ThemeComboBox(hwnd);
  else if (IsClass(hwnd, L"ComboBoxEx32"))
    ::SetWindowSubclass(hwnd, ComboBoxExProc, kSubclassId, 0);
  else if (IsClass(hwnd, L"SysListView32"))
    ThemeListView(hwnd);
  else if (IsClass(hwnd, L"msctls_statusbar32"))
  {
    SetTheme(hwnd, L"DarkMode_Explorer");
    ::SetWindowSubclass(hwnd, StatusBarProc, kSubclassId, 0);
  }
  else if (IsClass(hwnd, L"msctls_progress32"))
  {
    // there is no dark class for it. Without a theme it uses these colors
    if (g_Api.SetWindowTheme)
      g_Api.SetWindowTheme(hwnd, g_Dark ? L" " : NULL, g_Dark ? L" " : NULL);
    ::SendMessageW(hwnd, PBM_SETBARCOLOR, 0, (LPARAM)(g_Dark || g_Accent != 0 ? g_Palette.Accent : CLR_DEFAULT));
    if (g_Accent != 0 && !g_Dark && g_Api.SetWindowTheme)
      g_Api.SetWindowTheme(hwnd, L" ", L" "); // a themed bar has its own color
    ::SendMessageW(hwnd, PBM_SETBKCOLOR, 0, (LPARAM)(g_Dark ? g_Palette.Field : CLR_DEFAULT));
  }
  else if (IsClass(hwnd, L"ToolbarWindow32"))
  {
    const HWND tips = (HWND)::SendMessageW(hwnd, TB_GETTOOLTIPS, 0, 0);
    if (tips)
      SetTheme(tips, L"DarkMode_Explorer");
  }
  else if (IsClass(hwnd, L"ListBox") || IsClass(hwnd, L"msctls_updown32") || IsClass(hwnd, L"ScrollBar"))
    SetTheme(hwnd, L"DarkMode_Explorer");
  else if (IsClass(hwnd, L"#32770"))
    ::SetWindowSubclass(hwnd, DialogProc, kSubclassId, IsMessageBox(hwnd));
}

static BOOL CALLBACK ThemeChildProc(HWND hwnd, LPARAM)
{
  ThemeControl(hwnd);
  return TRUE;
}

bool EditColors(WPARAM wParam, LPARAM lParam, LRESULT &result)
{
  return OnCtlColor(WM_CTLCOLOREDIT, wParam, lParam, result);
}

void ThemeWindow(HWND hwnd)
{
  Init();
  if ((::GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CHILD) == 0)
    SetTitleBar(hwnd);
  ThemeControl(hwnd);
  ::EnumChildWindows(hwnd, ThemeChildProc, 0); // it's recursive
  ::RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}


static LRESULT CALLBACK DialogHook(int code, WPARAM wParam, LPARAM lParam)
{
  if (code == HC_ACTION)
  {
    const CWPRETSTRUCT *p = (const CWPRETSTRUCT *)lParam;
    if (p->message == WM_INITDIALOG && IsClass(p->hwnd, L"#32770"))
    {
      // system file dialogs and folder dialogs have their own dark mode
      const HMODULE module = (HMODULE)::GetWindowLongPtrW(p->hwnd, GWLP_HINSTANCE);
      if (module == g_hInstance || module == ::GetModuleHandleW(L"user32.dll"))
        ThemeWindow(p->hwnd);
    }
  }
  return ::CallNextHookEx(NULL, code, wParam, lParam);
}

void ThemeCurrentThread()
{
  static thread_local bool s_WasSet = false;
  if (s_WasSet)
    return;
  s_WasSet = true;
  Init();
  // Windows removes the hook, when the thread ends
  ::SetWindowsHookExW(WH_CALLWNDPROCRET, DialogHook, NULL, ::GetCurrentThreadId());
}


// ---------- changes at run time ----------

static BOOL CALLBACK UpdateWindowProc(HWND hwnd, LPARAM)
{
  const HMODULE module = (HMODULE)::GetWindowLongPtrW(hwnd, GWLP_HINSTANCE);
  if (module == g_hInstance || (IsClass(hwnd, L"#32770") && IsMessageBox(hwnd)))
  {
    ThemeWindow(hwnd);
    ::SendMessageW(hwnd, kThemeChangedMessage, 0, 0);
  }
  return TRUE;
}

void UpdateTheme()
{
  if (LoadColors())
    ::EnumThreadWindows(::GetCurrentThreadId(), UpdateWindowProc, 0);
}

void OnSettingChange(LPARAM lParam)
{
  if (lParam == 0
      || StringsAreEqualNoCase((const wchar_t *)lParam, L"ImmersiveColorSet")
      || IsHighContrast() != g_HighContrast)
    UpdateTheme();
}


// ---------- main window ----------

static bool GetMenuBarRect(HWND hwnd, RECT &rect)
{
  MENUBARINFO info;
  memset(&info, 0, sizeof(info));
  info.cbSize = sizeof(info);
  RECT window;
  if (!::GetMenuBarInfo(hwnd, OBJID_MENU, 0, &info) || !::GetWindowRect(hwnd, &window))
    return false;
  rect = info.rcBar;
  ::OffsetRect(&rect, -window.left, -window.top);
  return rect.bottom > rect.top;
}

// Windows draws a light line between the menu bar and the client area
static void DrawLineBelowMenuBar(HWND hwnd)
{
  RECT rect;
  if (!GetMenuBarRect(hwnd, rect))
    return;
  rect.top = rect.bottom;
  rect.bottom++;
  const HDC dc = ::GetWindowDC(hwnd);
  FillRectColor(dc, rect, g_Palette.Chrome);
  ::ReleaseDC(hwnd, dc);
}

static LRESULT CALLBACK FrameProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
{
  switch (message)
  {
    case WM_SETTINGCHANGE:
      OnSettingChange(lParam);
      break;
    case WM_ERASEBKGND:
    {
      RECT rect;
      ::GetClientRect(hwnd, &rect);
      FillRectColor((HDC)wParam, rect, g_Palette.Chrome);
      return TRUE;
    }
    case WM_UAHDRAWMENU:
      if (!g_HighContrast)
      {
        RECT rect;
        if (GetMenuBarRect(hwnd, rect))
          FillRectColor(((const UAHMENU *)lParam)->hdc, rect, g_Palette.Chrome);
        return 0;
      }
      break;
    case WM_UAHDRAWMENUITEM:
      if (!g_HighContrast)
      {
        const UAHDRAWMENUITEM *item = (const UAHDRAWMENUITEM *)lParam;
        wchar_t text[256];
        MENUITEMINFOW mi;
        memset(&mi, 0, sizeof(mi));
        mi.cbSize = sizeof(mi);
        mi.fMask = MIIM_STRING;
        mi.dwTypeData = text;
        mi.cch = Z7_ARRAY_SIZE(text) - 1;
        if (!::GetMenuItemInfoW(item->um.hmenu, (UINT)item->umi.iPosition, TRUE, &mi))
          break;
        const HDC dc = item->um.hdc;
        const UINT state = item->dis.itemState;
        RECT rect = item->dis.rcItem;
        FillRectColor(dc, rect, g_Palette.Chrome);
        if (state & (ODS_HOTLIGHT | ODS_SELECTED))
        {
          RECT back = rect;
          ::InflateRect(&back, -1, -1);
          FillRoundRect(dc, back, (state & ODS_SELECTED) ? g_Palette.Pressed : g_Palette.Hover);
        }
        ::SetBkMode(dc, TRANSPARENT);
        ::SetTextColor(dc, (state & (ODS_GRAYED | ODS_DISABLED | ODS_INACTIVE)) ? g_Palette.TextDim : g_Palette.Text);
        ::DrawTextW(dc, text, -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | ((state & ODS_NOACCEL) ? DT_HIDEPREFIX : 0));
        return 0;
      }
      break;
    case WM_NCPAINT:
    case WM_NCACTIVATE:
    {
      const LRESULT result = ::DefSubclassProc(hwnd, message, wParam, lParam);
      if (!g_HighContrast)
        DrawLineBelowMenuBar(hwnd);
      return result;
    }
    case WM_NCDESTROY:
      ::RemoveWindowSubclass(hwnd, FrameProc, kSubclassId);
      break;
  }
  return ::DefSubclassProc(hwnd, message, wParam, lParam);
}

void ThemeFrame(HWND hwnd)
{
  Init();
  ::SetWindowSubclass(hwnd, FrameProc, kSubclassId, 0);
  ThemeWindow(hwnd);
}

LRESULT DrawToolbar(NMTBCUSTOMDRAW *draw)
{
  const NMCUSTOMDRAW &nmcd = draw->nmcd;
  switch (nmcd.dwDrawStage)
  {
    case CDDS_PREERASE:
    {
      RECT rect;
      ::GetClientRect(nmcd.hdr.hwndFrom, &rect);
      FillRectColor(nmcd.hdc, rect, g_Palette.Chrome);
      return CDRF_SKIPDEFAULT;
    }
    case CDDS_PREPAINT:
      return CDRF_NOTIFYITEMDRAW;
    case CDDS_ITEMPREPAINT:
      if (!g_HighContrast)
      {
        const bool pressed = (nmcd.uItemState & (CDIS_SELECTED | CDIS_CHECKED)) != 0;
        if (pressed || (nmcd.uItemState & CDIS_HOT))
          FillRoundRect(nmcd.hdc, nmcd.rc, pressed ? g_Palette.Pressed : g_Palette.Hover);
        draw->clrText = (nmcd.uItemState & CDIS_DISABLED) ? g_Palette.TextDim : g_Palette.Text;
        return TBCDRF_NOBACKGROUND | TBCDRF_NOEDGES | TBCDRF_NOOFFSET | TBCDRF_USECDCOLORS;
      }
  }
  return CDRF_DODEFAULT;
}

}
