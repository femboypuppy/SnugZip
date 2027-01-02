// Theme.h : light and dark colors for the windows and dialogs

#ifndef SNUGZIP_INC_THEME_H
#define SNUGZIP_INC_THEME_H

#include "../../../Common/MyWindows.h"

#include <CommCtrl.h>

namespace NSnug {

enum ETheme
{
  kTheme_System,
  kTheme_Light,
  kTheme_Dark,
  kTheme_Black,   // dark, with a fully black background
  kTheme_Count
};

struct CPalette
{
  COLORREF Chrome;    // window frame area: menu bar, toolbar, status bar, dialogs
  COLORREF Surface;   // file list
  COLORREF Field;     // edit and combo boxes
  COLORREF Text;
  COLORREF TextDim;
  COLORREF Border;
  COLORREF Hover;
  COLORREF Pressed;
  COLORREF Accent;
  COLORREF Marked;    // items that are marked in the "alternative selection" mode
};

bool IsWine(); // on Linux
bool IsDark();
bool HasAccent(); // the user chose a highlight color
const unsigned kNumAccents = 6;
const CPalette &Palette();

/* Reads the setting again. Then it updates all windows of the current thread.
   The top-level windows get kThemeChangedMessage, if the colors were changed. */
void UpdateTheme();
const UINT kThemeChangedMessage = WM_APP + 0x3A5;

// call it from the WM_SETTINGCHANGE handler
void OnSettingChange(LPARAM lParam);

// All dialogs and message boxes that this thread opens later will use the theme.
void ThemeCurrentThread();

// Applies the theme to the window and all its child windows. It can be called again.
void ThemeWindow(HWND hwnd);
// colors of an edit box in a window that is not a dialog: call it for WM_CTLCOLOREDIT
bool EditColors(WPARAM wParam, LPARAM lParam, LRESULT &result);

// the main window: title bar and menu bar
void ThemeFrame(HWND hwnd);

LRESULT DrawToolbar(NMTBCUSTOMDRAW *draw);

int Scale(int size96);  // pixels at 96 DPI -> pixels of the current DPI
void FillRectColor(HDC dc, const RECT &rect, COLORREF color);
void FillRoundRect(HDC dc, const RECT &rect, COLORREF color);
HICON LoadThemeIcon(UINT lightIconID, int size);  // (lightIconID + 1) is the icon for dark mode

}

#endif
