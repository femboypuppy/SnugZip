// PreviewPane.cpp

#include "StdAfx.h"

#include <algorithm>
#include <objidl.h>
#ifndef min
namespace Gdiplus { using std::min; using std::max; }
#endif
#include <gdiplus.h>
#include <mmsystem.h>

#include "../../../Common/Defs.h"
#include "../../../Common/StringConvert.h"
#include "../../../Common/UTFConvert.h"

#include "../../../Windows/DLL.h"
#include "../../../Windows/FileDir.h"
#include "../../../Windows/FileFind.h"
#include "../../../Windows/FileIO.h"
#include "../../../Windows/Registry.h"

#include "PreviewPane.h"
#include "PreviewPdf.h"
#include "Theme.h"
#include "Words.h"

using namespace NWindows;
using namespace NFile;

extern HINSTANCE g_hInstance;

namespace NSnug {

static LPCTSTR const kKeyPath = TEXT("Software\\SnugZip\\FM");
static LPCTSTR const kPreview = TEXT("Preview");

enum EKind { kKind_None, kKind_Picture, kKind_Text, kKind_Pdf, kKind_Sound };

static const UINT_PTR kTimer_Start = 1;  // not for every file while an arrow key is held
static const UINT_PTR kTimer_Wait = 2;

static const UInt64 kMaxPicture = (UInt64)1 << 25;
static const UInt64 kMaxText = (UInt64)1 << 22;
static const UInt32 kTextShown = 1 << 16;
static const UInt64 kMaxSound = (UInt64)1 << 28;
static const int kPlayId = 100;

static int g_On = -1;
static HWND g_Pane;
static HWND g_Text;
static HWND g_Play;
static bool g_Sound;          // a sound is open
static bool g_Playing;
static unsigned g_Step;       // which of the inner archives is taken out
static FString g_Current;     // the archive file that the next step reads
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
  static const char * const kSounds[] = { "wav", "mp3", "wma", "mid", "midi", "m4a" };
  for (unsigned i = 0; i < Z7_ARRAY_SIZE(kSounds); i++)
    if (ext.IsEqualTo(kSounds[i]))
      return kKind_Sound;
  if (ext.IsEqualTo("pdf"))
    return kKind_Pdf;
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

static void SetPlaying(bool playing)
{
  g_Playing = playing;
  ::SetWindowTextW(g_Play, Tr(playing ? "Stop" : "Play"));
}

static void CloseSound()
{
  if (g_Sound)
    ::mciSendStringW(L"close snugsound", NULL, 0, NULL);
  g_Sound = false;
  g_Playing = false;
  ::ShowWindow(g_Play, SW_HIDE);
}

void TogglePreviewSound()
{
  if (!g_Sound)
    return;
  if (g_Playing)
    ::mciSendStringW(L"stop snugsound", NULL, 0, NULL);
  else if (::mciSendStringW(L"play snugsound from 0 notify", NULL, 0, g_Pane) != 0)
    return;
  SetPlaying(!g_Playing);
}

static void Clear()
{
  CloseSound(); // before its file is deleted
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
  if (g_Kind == kKind_Sound)
  {
    UString command (L"open \"");
    command += fs2us(path);
    command += L"\" alias snugsound";
    if (::mciSendStringW(command, NULL, 0, NULL) != 0)
    {
      command += L" type mpegvideo";
      if (::mciSendStringW(command, NULL, 0, NULL) != 0)
      {
        ShowMessage(Tr("No preview"));
        return;
      }
    }
    g_Sound = true;
    SetPlaying(false);
    ::ShowWindow(g_Play, SW_SHOWNA);
    return;
  }
  if (g_Kind == kKind_Pdf)
  {
    IStream *stream = RenderPdfPage(fs2us(path));
    if (stream)
    {
      g_Image = Gdiplus::Image::FromStream(stream);
      stream->Release();
    }
    if (!g_Image || g_Image->GetLastStatus() != Gdiplus::Ok)
    {
      delete g_Image;
      g_Image = NULL;
      ShowMessage(Tr("No preview"));
      return;
    }
    ::InvalidateRect(g_Pane, NULL, TRUE);
    return;
  }

  NIO::CInFile file;
  UInt64 length = 0;
  if (!file.Open(path) || !file.GetLength(length) || length > kMaxPicture)
  {
    ShowMessage(Tr("No preview"));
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
      ShowMessage(Tr("No preview"));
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


static UString LeafName(const UString &path)
{
  int pos = path.ReverseFind(L'\\');
  pos = MyMax(pos, path.ReverseFind(L'/'));
  return path.Ptr((unsigned)(pos + 1));
}

static FString StepFolder()
{
  FString folder = g_Folder;
  folder.Add_PathSepar();
  folder.Add_UInt32(g_Step);
  return folder;
}

// takes the next inner archive, or at last the file itself, out of the current archive
static void RunStep()
{
  // 7z.exe does it in the background. "-p-" is an empty password: it never asks
  const FString program = NDLL::GetModuleDirPrefix() + FTEXT("7z.exe");
  UString line;
  AddArg(line, fs2us(program));
  line += " e -bd -y -spd -p-";
  AddArg(line, UString("-o") + fs2us(StepFolder()));
  line += " --";
  AddArg(line, fs2us(g_Current));
  AddArg(line, g_Step < g_Item.Inner.Size() ? g_Item.Inner[g_Step] : g_Item.Path);

  STARTUPINFOW si;
  memset(&si, 0, sizeof(si));
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi;
  if (!::CreateProcessW(fs2us(program), line.GetBuf(), NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
  {
    ShowMessage(Tr("No preview"));
    return;
  }
  ::CloseHandle(pi.hThread);
  g_Process = pi.hProcess;
  ::SetTimer(g_Pane, kTimer_Wait, 50, NULL);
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
  g_Step = 0;
  g_Current = us2fs(g_Item.Archive);
  RunStep();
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
  const bool last = g_Step >= g_Item.Inner.Size();
  FString path = StepFolder();
  path.Add_PathSepar();
  path += us2fs(last ? g_Item.Name : LeafName(g_Item.Inner[g_Step]));
  NFind::CFileInfo info;
  if (code != 0 || !info.Find(path) || info.IsDir())
    ShowMessage(Tr("No preview"));
  else if (!last)
  {
    g_Current = path;
    g_Step++;
    RunStep();
    return;
  }
  else
    Load(path);
  if (!g_Sound) // a sound is played from its file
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
    case WM_COMMAND:
      if (LOWORD(wParam) == kPlayId)
        TogglePreviewSound();
      return 0;
    case MM_MCINOTIFY:
      if (wParam == MCI_NOTIFY_SUCCESSFUL && g_Playing)
        SetPlaying(false);
      return 0;
    case WM_SIZE:
    {
      const int gap = Scale(8);
      ::MoveWindow(g_Play, MyMax(((int)LOWORD(lParam) - Scale(100)) / 2, gap), MyMax((int)HIWORD(lParam) / 2 - Scale(16), 0),
          Scale(100), Scale(32), TRUE);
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
  g_Play = ::CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON,
      0, 0, 0, 0, g_Pane, (HMENU)(INT_PTR)kPlayId, g_hInstance, NULL);
  ::SendMessageW(g_Play, WM_SETFONT, (WPARAM)::GetStockObject(DEFAULT_GUI_FONT), FALSE);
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
  bool same = item.Name == g_Item.Name && item.Path == g_Item.Path && item.Archive == g_Item.Archive
      && item.Size == g_Item.Size && item.Inner.Size() == g_Item.Inner.Size();
  for (unsigned i = 0; same && i < item.Inner.Size(); i++)
    same = item.Inner[i] == g_Item.Inner[i];
  if (same)
    return;
  Clear();
  g_Item = item;
  g_Kind = KindOf(item.Name);
  if (!item.Name.IsEmpty())
  {
    const UInt64 maxSize = g_Kind == kKind_Text ? kMaxText : g_Kind == kKind_Sound ? kMaxSound : kMaxPicture;
    if (g_Kind == kKind_None || item.Size > maxSize)
      g_Message = Tr("No preview");
    else if (item.Encrypted)
      g_Message = Tr("This file needs a password");
    else
      ::SetTimer(g_Pane, kTimer_Start, 200, NULL);
  }
  ::InvalidateRect(g_Pane, NULL, TRUE);
}

}
