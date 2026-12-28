# Makes pictures of the main windows in both themes, and finds light parts in the dark theme. usage: tests\screenshots.ps1 -Dir <program dir> -Out <dir>
param([Parameter(Mandatory)][string]$Dir, [Parameter(Mandatory)][string]$Out)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
Add-Type -ReferencedAssemblies System.Drawing.Common, System.Drawing.Primitives @'
using System; using System.Drawing; using System.Runtime.InteropServices;
public static class Shot {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindWindowExW(IntPtr parent, IntPtr after, string cls, string title);
  [DllImport("user32.dll")] static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  static IntPtr FindList(IntPtr h) {
    IntPtr list = FindWindowExW(h, IntPtr.Zero, "SysListView32", null);
    for (IntPtr c = IntPtr.Zero; list == IntPtr.Zero && (c = FindWindowExW(h, c, null, null)) != IntPtr.Zero;)
      list = FindList(c);
    return list;
  }
  public static int RowHeight(IntPtr window) {
    IntPtr list = FindList(window);
    if (list == IntPtr.Zero) throw new Exception("no file list");
    Func<int, int> height = n => (int)(SendMessageW(list, 0x1040 /* LVM_APPROXIMATEVIEWRECT */, (IntPtr)n, (IntPtr)(-1)).ToInt64() >> 16) & 0xFFFF;
    return height(2) - height(1);
  }
  // The part of light pixels in the lightest band of the window, and its position. Text gives about 0.2,
  // a light menu bar, header or row of buttons gives more than 0.4.
  public static double LightestBand(Bitmap b, int width, int height, out int top) {
    const int band = 8;
    double max = 0; top = 0;
    for (int y = 8; y + band <= height - 10; y += band) {
      int light = 0, all = 0;
      for (int k = 0; k < band; k += 2)
        for (int x = 10; x < width - 10; x += 2, all++)
          if (b.GetPixel(x, y + k).GetBrightness() > 0.7f) light++;
      double v = (double)light / all;
      if (v > max) { max = v; top = y; }
    }
    return max;
  }
}
'@
[Shot]::SetProcessDPIAware() | Out-Null
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path
$data = Join-Path ([IO.Path]::GetTempPath()) 'SnugZip demo'
New-Item -ItemType Directory -Force "$data\Photos", "$data\Notes" | Out-Null
Set-Content "$data\Notes\todo.txt" ('feed the cat ' * 4000)
Copy-Item "$Dir\SnugZip.exe" "$data\Photos\cat.bmp"
Copy-Item "$Dir\7z.dll" "$data\music.wav"
Copy-Item "$Dir\Lang\*.txt" "$data\Notes"
Remove-Item -ErrorAction Ignore "$data\backup.*"
& "$Dir\7z.exe" a "$data\backup.7z" "$data\*" | Out-Null
& "$Dir\7z.exe" a "$data\backup.zip" "$data\Notes" | Out-Null
& "$Dir\7z.exe" a -psecret -mhe=on "$data\secret.7z" "$data\Notes" | Out-Null
# random data takes long to compress, so the progress window stays open
$bytes = New-Object byte[] (200MB)
(New-Object Random 1).NextBytes($bytes)
[IO.File]::WriteAllBytes("$data\big.bin", $bytes)

function Get-FrontProcessId {
  $id = [uint32]0
  [Shot]::GetWindowThreadProcessId([Shot]::GetForegroundWindow(), [ref]$id) | Out-Null
  $id
}

$lightParts = @()
function Save($Name, $Hwnd) {
  Start-Sleep -Milliseconds 900
  # another window in front would be in the picture, and it would get the keys
  $front = Get-FrontProcessId
  if ($front -ne $p.Id) {
    Get-Process | Where-Object { $_.MainWindowHandle -ne [IntPtr]::Zero } | Format-Table Id, Name, MainWindowTitle | Out-Host
    throw "$Name is behind a window of process $front ($((Get-Process -Id $front).Name))"
  }
  $r = New-Object Shot+RECT
  if (-not [Shot]::GetWindowRect($Hwnd, [ref]$r)) { throw "no window for $Name" }
  $b = New-Object System.Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
  $g = [System.Drawing.Graphics]::FromImage($b)
  $g.CopyFromScreen($r.L, $r.T, 0, 0, $b.Size)
  $b.Save("$Out\$Name.png")
  $top = 0
  $light = [Shot]::LightestBand($b, $b.Width, $b.Height, [ref]$top)
  '{0}: {1:P0} light at y={2}' -f $Name, $light, $top | Out-Host
  # proves that the picture shows the window, and that the measurement works
  if ($Name -like 'light*' -and $light -lt 0.8) { throw "$Name is not light" }
  if ($Name -like 'dark*') {
    if ($light -gt 0.35) {
      $script:lightParts += $Name
      for ($y = [Math]::Max($top - 16, 0); $y -lt $top + 24; $y += 3) {
        "  y=$y " + ((20, 100, 200, 300, 500 | Where-Object { $_ -lt $b.Width } | ForEach-Object { "x=$_ " + $b.GetPixel($_, $y).Name }) -join '  ') | Out-Host
      }
    }
  }
  if ($Name -match '^dark-(8|9|10|11)') { # TEMPORARY, to look at the pictures in the log
    $small = New-Object System.Drawing.Bitmap $b, ([int]($b.Width * 0.75)), ([int]($b.Height * 0.75))
    $m = New-Object IO.MemoryStream
    $small.Save($m, [System.Drawing.Imaging.ImageFormat]::Png)
    "IMG $Name " + [Convert]::ToBase64String($m.ToArray()) | Out-Host
  }
  $g.Dispose(); $b.Dispose()
}
function Send($Keys) { [System.Windows.Forms.SendKeys]::SendWait($Keys); Start-Sleep -Milliseconds 700 }

# waits for the main window. IntPtr.Zero is true in PowerShell, so it needs the comparison
function Start-App($Exe, $Arguments) {
  $p = Start-Process -PassThru "$Dir\$Exe" $Arguments
  for ($i = 0; $i -lt 60 -and $p.MainWindowHandle -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 250; $p.Refresh() }
  [Shot]::SetForegroundWindow($p.MainWindowHandle) | Out-Null
  Start-Sleep -Milliseconds 500
  # Esc closes the Start and Search panels, and after a key Windows lets this script change the front window
  for ($i = 0; $i -lt 10 -and (Get-FrontProcessId) -ne $p.Id; $i++) {
    Send '{ESC}'
    [Shot]::SetForegroundWindow($p.MainWindowHandle) | Out-Null
    Start-Sleep -Milliseconds 500
  }
  $p
}

$key = 'HKCU:\Software\SnugZip\FM'
New-Item -Force $key | Out-Null
foreach ($theme in 'light', 'dark') {
  # Windows can open another window in the middle, for example on a new machine. Then the pictures are made again
  for ($attempt = 1; ; $attempt++) {
    (New-Object -ComObject Shell.Application).MinimizeAll()
    Start-Sleep 1
    try {
      Set-ItemProperty $key Theme ([int]($theme -eq 'dark') + 1) -Type DWord
      $p = Start-App SnugZip.exe "`"$data\backup.7z`""
      $h = $p.MainWindowHandle
      # Windows draws small icons (16 pixels) as high as the row. In a higher row, a part of the next icon is visible
      $row = [Shot]::RowHeight($h)
      "row height: $row" | Out-Host
      if ($row -lt 16 -or $row -gt 22) { throw "wrong row height: $row" }
      Save "$theme-1-main" $h
      Send '%t'; Save "$theme-2-menu" $h; Send '{ESC}{ESC}'
      Send '%t'; Send 'o'; Save "$theme-3-appearance" $h
      Send '^{PGDN}'; Save "$theme-4-associations" $h
      Send '^{PGDN}'; Save "$theme-5-contextmenu" $h
      Send '{ESC}'
      Send '%h'; Send 'a'; Save "$theme-6-about" $h
      Send '{ESC}'
      $p.CloseMainWindow() | Out-Null
      if (-not $p.WaitForExit(5000)) { $p.Kill() }

      $p = Start-App SnugZipG.exe "a -ad `"$data\new.7z`" `"$data\Notes`""
      Save "$theme-7-add" $p.MainWindowHandle
      $p.Kill()

      # the dialog in front, which is not always the main window of the program
      foreach ($d in @(
          @{ Name = '8-extract'; Args = "x -ad `"$data\backup.7z`" -o`"$data\out`"" },
          @{ Name = '9-password'; Args = "x `"$data\secret.7z`" -o`"$data\out`"" },
          @{ Name = '10-replace'; Args = "x `"$data\backup.zip`" -o`"$data`"" },
          @{ Name = '11-progress'; Args = "a -mx9 `"$data\big-$theme.7z`" `"$data\big.bin`"" })) {
        $p = Start-App SnugZipG.exe $d.Args
        Start-Sleep 2
        Save "$theme-$($d.Name)" ([Shot]::GetForegroundWindow())
        $p.Kill()
        $p.WaitForExit()
      }
      break
    } catch {
      if ($attempt -eq 3 -or "$_" -notmatch 'is behind a window') { throw }
      "$_. Trying again" | Out-Host
      $p | Stop-Process -Force -ErrorAction Ignore
    }
  }
}
Remove-Item -Recurse -Force $data
if ($lightParts) { throw "Light parts in the dark theme: $lightParts" }
