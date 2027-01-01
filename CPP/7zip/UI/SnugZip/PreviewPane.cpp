// PreviewPane.cpp

#include "StdAfx.h"

#include <algorithm>
#include <objidl.h>
#ifndef min
namespace Gdiplus { using std::min; using std::max; }
#endif
#include <gdiplus.h>

#include "../../../Common/Defs.h"
#include "../../../Common/StringConvert.h"
#include "../../../Common/UTFConvert.h"

#include "../../../Windows/DLL.h"
#include "../../../Windows/FileDir.h"
#include "../../../Windows/FileFind.h"
#include "../../../Windows/FileIO.h"
#include "../../../Windows/Registry.h"

#include "PreviewPane.h"
#include "Theme.h"

using namespace NWindows;
using namespace NFile;

extern HINSTANCE g_hInstance;

namespace NSnug {

static LPCTSTR const kKeyPath = TEXT("Software\\SnugZip\\FM");
static LPCTSTR const kPreview = TEXT("Preview");

enum EKind { kKind_None, kKind_Picture, kKind_Text };

static const UINT_PTR kTimer_Start = 1;  // not for every file while an arrow key is held
static const UINT_PTR kTimer_Wait = 2;

static const UInt64 kMaxPicture = (UInt64)1 << 25;
static const UInt64 kMaxText = (UInt64)1 << 22;
static const UInt32 kTextShown = 1 << 16;

static int g_On = -1;
static HWND g_Pane;
static HWND g_Text;
static CPreviewItem g_Item;
static EKind g_Kind;
static UString g_Message;
static HANDLE g_Process;
static FString g_Folder;     // for the file that is taken out of the archive
static Gdiplus::Image *g_Image;
static ULONG_PTR g_Gdiplus;

bool IsPreviewOn()
{
  if (g_On < 0)
  {
    NRegistry::CKey key;
    UInt32 value = 0;
    if (key.Open(HKEY_CURRENT_USER, kKeyPath, KEY_READ) != ERROR_SUCCESS
        || key.GetValue_UInt32_IfOk(kPreview, value) != ERROR_SUCCESS)
      value = 0;
    g_On = value != 0;
  }
  return g_On != 0;
}

void SetPreviewOn(bool on)
{
  g_On = on;
  NRegistry::CKey key;
  if (key.Create(HKEY_CURRENT_USER, kKeyPath) == ERROR_SUCCESS)
    key.SetValue(kPreview, (UInt32)(on ? 1 : 0));
}

int PreviewWidth(int windowWidth)
{
  return IsPreviewOn() ? MyMin(Scale(320), windowWidth / 3) : 0;
}


static EKind KindOf(const UString &name)
{
  const int dot = name.ReverseFind_Dot();
  if (dot < 0)
    return kKind_None;
  UString ext = name.Ptr((unsigned)dot + 1);
  ext.MakeLower_Ascii();
  static const char * const kPictures[] = { "png", "jpg", "jpeg", "gif", "bmp", "ico", "tif", "tiff" };
  static const char * const kTexts[] = { "txt", "md", "log", "ini", "json", "xml", "yml", "yaml", "toml", "c", "cpp", "h",
      "cs", "py", "js", "ts", "html", "htm", "css", "csv", "sh", "bat", "cmd", "ps1", "rc", "nfo", "diz", "srt" };
  for (unsigned i = 0; i < Z7_ARRAY_SIZE(kPictures); i++)
    if (ext.IsEqualTo(kPictures[i]))
      return kKind_Picture;
  for (unsigned i = 0; i < Z7_ARRAY_SIZE(kTexts); i++)
    if (ext.IsEqualTo(kTexts[i]))
      return kKind_Text;
  return kKind_None;
}


static void DeleteTemporary()
{
  if (g_Process)
  {
    ::TerminateProcess(g_Process, 1);
    ::WaitForSingleObject(g_Process, 2000);
    ::CloseHandle(g_Process);
    g_Process = NULL;
  }
  if (!g_Folder.IsEmpty())
  {
    NDir::RemoveDirWithSubItems(g_Folder);
    g_Folder.Empty();
  }
}

static void Clear()
{
  ::KillTimer(g_Pane, kTimer_Start);
  ::KillTimer(g_Pane, kTimer_Wait);
  DeleteTemporary();
  delete g_Image;
  g_Image = NULL;
  g_Message.Empty();
  ::ShowWindow(g_Text, SW_HIDE);
  ::SetWindowTextW(g_Text, L"");
}


static void ShowMessage(const wchar_t *message)
{
  g_Message = message;
  ::InvalidateRect(g_Pane, NULL, TRUE);
}


// the file is read into memory, so it can be deleted at once
static void Load(const FString &path)
{
  NIO::CInFile file;
  UInt64 length = 0;
  if (!file.Open(path) || !file.GetLength(length) || length > kMaxPicture)
  {
    ShowMessage(L"No preview");
    return;
  }
  const UInt32 size = (g_Kind == kKind_Text && length > kTextShown) ? kTextShown : (UInt32)length;
  const HGLOBAL memory = ::GlobalAlloc(GMEM_MOVEABLE, (SIZE_T)size + 2);
  if (!memory)
    return;
  Byte *data = (Byte *)::GlobalLock(memory);
  size_t processed = size;
  if (!file.ReadFull(data, size, processed))
    processed = 0;
  data[processed] = 0;
  data[processed + 1] = 0;

  if (g_Kind == kKind_Text)
  {
    UString text;
    if (processed >= 2 && data[0] == 0xFF && data[1] == 0xFE)
      text = (const wchar_t *)(const void *)(data + 2);
    else
    {
      const char *s = (const char *)data;
      if (processed >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF)
        s += 3;
      const AString a(s);
      if (!ConvertUTF8ToUnicode(a, text))
        text = MultiByteToUnicodeString(a);
    }
    ::GlobalUnlock(memory);
    ::GlobalFree(memory);
    // an edit control needs "\r\n"
    text.Replace(L"\r\n", L"\n");
    text.Replace(L"\n", L"\r\n");
    ::SetWindowTextW(g_Text, text);
    ::ShowWindow(g_Text, SW_SHOWNA);
  }
  else
  {
    ::GlobalUnlock(memory);
    IStream *stream = NULL;
    // GDI+ reads from the stream later too, so the stream owns the memory
    if (::CreateStreamOnHGlobal(memory, TRUE, &stream) != S_OK)
    {
      ::GlobalFree(memory);
      return;
    }
    g_Image = Gdiplus::Image::FromStream(stream);
    stream->Release();
    if (!g_Image || g_Image->GetLastStatus() != Gdiplus::Ok)
    {
      delete g_Image;
      g_Image = NULL;
      ShowMessage(L"No preview");
      return;
    }
  }
  ::InvalidateRect(g_Pane, NULL, TRUE);
}


// an argument of the command line, as CommandLineToArgvW() reads it
static void AddArg(UString &line, const UString &arg)
{
  line.Add_Space_if_NotEmpty();
  line.Add_Char('"');
  unsigned slashes = 0;
  for (unsigned i = 0; i < arg.Len(); i++)
  {
    const wchar_t c = arg[i];
    if (c == '"')
      for (slashes++; slashes != 0; slashes--)
        line.Add_Char('\\');
    slashes = (c == '\\') ? slashes + 1 : 0;
    line += c;
  }
  for (; slashes != 0; slashes--)
    line.Add_Char('\\');
  line.Add_Char('"');
}


static void Start()
{
  if (g_Item.Archive.IsEmpty())
  {
    Load(us2fs(g_Item.Path));
    return;
  }
  FString temp;
  if (!NDir::MyGetTempPath(temp))
    return;
  temp += "SnugZip-preview-";
  temp.Add_UInt32(::GetCurrentProcessId());
  NDir::RemoveDirWithSubItems(temp);
  if (!NDir::CreateComplexDir(temp))
    return;
  g_Folder = temp;

  // 7z.exe does it in the background. "-p-" is an empty password: it never asks
  const FString program = NDLL::GetModuleDirPrefix() + FTEXT("7z.exe");
  UString line;
  AddArg(line, fs2us(program));
  line += " e -bd -y -spd -p-";
  AddArg(line, UString("-o") + fs2us(temp));
  line += " --";
  AddArg(line, g_Item.Archive);
  AddArg(line, g_Item.Path);

  STARTUPINFOW si;
  memset(&si, 0, sizeof(si));
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi;
  if (!::CreateProcessW(fs2us(program), line.GetBuf(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
  {
    ShowMessage(L"No preview");
    return;
  }
  ::CloseHandle(pi.hThread);
  g_Process = pi.hProcess;
  ::SetTimer(g_Pane, kTimer_Wait, 50, NULL);
}


static void Wait()
{
  if (!g_Process || ::WaitForSingleObject(g_Process, 0) != WAIT_OBJECT_0)
    return;
  ::KillTimer(g_Pane, kTimer_Wait);
  DWORD code = 1;
  ::GetExitCodeProcess(g_Process, &code);
  ::CloseHandle(g_Process);
  g_Process = NULL;
  FString path = g_Folder;
  path.Add_PathSepar();
  path += us2fs(g_Item.Name);
  NFind::CFileInfo info;
  if (code == 0 && info.Find(path) && !info.IsDir())
    Load(path);
  else
    ShowMessage(L"No preview");
  DeleteTemporary();
}


static void Paint(HWND hwnd)
{
  PAINTSTRUCT ps;
  const HDC dc = ::BeginPaint(hwnd, &ps);
  const CPalette &pal = Palette();
  RECT rect;
  ::GetClientRect(hwnd, &rect);
  FillRectColor(dc, rect, pal.Surface);
  RECT line = rect;
  line.right = line.left + 1;
  FillRectColor(dc, line, pal.Border);

  const int gap = Scale(8);
  RECT area = rect;
  ::InflateRect(&area, -gap, -gap);
  area.bottom -= Scale(40);

  if (g_Image)
  {
    const int w = (int)g_Image->GetWidth();
    const int h = (int)g_Image->GetHeight();
    const int aw = area.right - area.left;
    const int ah = area.bottom - area.top;
    if (w > 0 && h > 0 && aw > 0 && ah > 0)
    {
      // smaller, but not bigger than the picture
      int dw = MyMin(w, aw);
      int dh = ::MulDiv(h, dw, w);
      if (dh > ah)
      {
        dh = ah;
        dw = ::MulDiv(w, dh, h);
      }
      Gdiplus::Graphics graphics(dc);
      graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
      graphics.DrawImage(g_Image, area.left + (aw - dw) / 2, area.top + (ah - dh) / 2, dw, dh);
    }
  }

  const HGDIOBJ font = ::SelectObject(dc, ::GetStockObject(DEFAULT_GUI_FONT));
  ::SetBkMode(dc, TRANSPARENT);
  ::SetTextColor(dc, pal.TextDim);
  if (!g_Message.IsEmpty())
    ::DrawTextW(dc, g_Message, -1, &area, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
  RECT nameRect = rect;
  ::InflateRect(&nameRect, -gap, -gap);
  nameRect.top = nameRect.bottom - Scale(24);
  ::SetTextColor(dc, pal.Text);
  ::DrawTextW(dc, g_Item.Name, -1, &nameRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
  ::SelectObject(dc, font);
  ::EndPaint(hwnd, &ps);
}


static LRESULT CALLBACK PaneProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
  switch (message)
  {
    case WM_PAINT:
      Paint(hwnd);
      return 0;
    case WM_ERASEBKGND:
      return 1;
    case WM_SIZE:
    {
      const int gap = Scale(8);
      ::MoveWindow(g_Text, gap, gap, MyMax((int)LOWORD(lParam) - gap * 2, 0),
          MyMax((int)HIWORD(lParam) - gap * 2 - Scale(40), 0), TRUE);
      return 0;
    }
    case WM_TIMER:
      if (wParam == kTimer_Start)
      {
        ::KillTimer(hwnd, kTimer_Start);
        Start();
      }
      else
        Wait();
      return 0;
    case WM_CTLCOLORSTATIC: // a read-only edit control
    case WM_CTLCOLOREDIT:
    {
      static HBRUSH brush;
      static COLORREF color;
      const CPalette &pal = Palette();
      if (!brush || color != pal.Surface)
      {
        if (brush)
          ::DeleteObject(brush);
        color = pal.Surface;
        brush = ::CreateSolidBrush(color);
      }
      ::SetTextColor((HDC)wParam, pal.Text);
      ::SetBkColor((HDC)wParam, pal.Surface);
      return (LRESULT)brush;
    }
    case WM_DESTROY:
      Clear();
      return 0;
  }
  return ::DefWindowProcW(hwnd, message, wParam, lParam);
}


static void Create(HWND parent)
{
  Gdiplus::GdiplusStartupInput input;
  Gdiplus::GdiplusStartup(&g_Gdiplus, &input, NULL);
  WNDCLASSW wc;
  memset(&wc, 0, sizeof(wc));
  wc.lpfnWndProc = PaneProc;
  wc.hInstance = g_hInstance;
  wc.hCursor = ::LoadCursor(NULL, IDC_ARROW);
  wc.lpszClassName = L"SnugZipPreview";
  ::RegisterClassW(&wc);
  g_Pane = ::CreateWindowExW(0, wc.lpszClassName, L"Preview", WS_CHILD | WS_CLIPCHILDREN,
      0, 0, 0, 0, parent, NULL, g_hInstance, NULL);
  // screen readers name the edit control after the text before it
  ::CreateWindowExW(0, L"STATIC", L"Preview of the text", WS_CHILD, 0, 0, 0, 0, g_Pane, NULL, g_hInstance, NULL);
  g_Text = ::CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VSCROLL | WS_TABSTOP | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
      0, 0, 0, 0, g_Pane, NULL, g_hInstance, NULL);
  ::SendMessageW(g_Text, WM_SETFONT, (WPARAM)::GetStockObject(DEFAULT_GUI_FONT), FALSE);
  ThemeWindow(g_Pane);
}


void MovePreview(HWND parent, int x, int y, int width, int height)
{
  if (width == 0)
  {
    if (g_Pane)
    {
      ::ShowWindow(g_Pane, SW_HIDE);
      Clear();
      g_Item = CPreviewItem();
    }
    return;
  }
  if (!g_Pane)
    Create(parent);
  ::MoveWindow(g_Pane, x, y, width, height, TRUE);
  ::ShowWindow(g_Pane, SW_SHOWNA);
}


void ShowPreview(const CPreviewItem &item)
{
  if (!g_Pane || !IsPreviewOn())
    return;
  if (item.Name == g_Item.Name && item.Path == g_Item.Path && item.Archive == g_Item.Archive && item.Size == g_Item.Size)
    return;
  Clear();
  g_Item = item;
  g_Kind = KindOf(item.Name);
  if (!item.Name.IsEmpty())
  {
    if (g_Kind == kKind_None || item.Size > (g_Kind == kKind_Picture ? kMaxPicture : kMaxText))
      g_Message = L"No preview";
    else if (item.Encrypted)
      g_Message = L"This file needs a password";
    else
      ::SetTimer(g_Pane, kTimer_Start, 200, NULL);
  }
  ::InvalidateRect(g_Pane, NULL, TRUE);
}

}
