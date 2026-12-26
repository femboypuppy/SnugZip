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
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int t, bool r);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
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

$lightParts = @()
function Save($Name, $Width = 1000, $Height = 660) {
  Start-Sleep -Milliseconds 900
  $b = New-Object System.Drawing.Bitmap 1000, 700
  $g = [System.Drawing.Graphics]::FromImage($b)
  $g.CopyFromScreen(0, 0, 0, 0, $b.Size)
  $b.Save("$Out\$Name.png")
  if ($Name -like 'dark*') {
    $top = 0
    $light = [Shot]::LightestBand($b, [Math]::Min($Width, 1000), [Math]::Min($Height, 700), [ref]$top)
    '{0}: {1:P0} light at y={2}' -f $Name, $light, $top | Out-Host
    if ($light -gt 0.35) {
      $script:lightParts += $Name
      for ($y = [Math]::Max($top - 16, 0); $y -lt $top + 24; $y += 3) {
        "  y=$y " + ((8, 100, 200, 300, 500, 700, 900 | ForEach-Object { "x=$_ " + $b.GetPixel($_, $y).Name }) -join '  ') | Out-Host
      }
    }
  }
  $g.Dispose(); $b.Dispose()
}
function Send($Keys) { [System.Windows.Forms.SendKeys]::SendWait($Keys); Start-Sleep -Milliseconds 700 }

$key = 'HKCU:\Software\SnugZip\FM'
New-Item -Force $key | Out-Null
foreach ($theme in 'light', 'dark') {
  Set-ItemProperty $key Theme ([int]($theme -eq 'dark') + 1) -Type DWord
  $p = Start-Process -PassThru "$Dir\SnugZip.exe" "`"$data\backup.7z`""
  for ($i = 0; $i -lt 40 -and -not $p.MainWindowHandle; $i++) { Start-Sleep -Milliseconds 250; $p.Refresh() }
  $h = $p.MainWindowHandle
  [Shot]::MoveWindow($h, 0, 0, 1000, 660, $true) | Out-Null
  [Shot]::SetForegroundWindow($h) | Out-Null
  Save "$theme-1-main"
  Send '%t'; Save "$theme-2-menu"; Send '{ESC}{ESC}'
  Send '%t'; Send 'o'; Save "$theme-3-appearance"
  Send '^{PGDN}'; Save "$theme-4-associations"
  Send '^{PGDN}'; Save "$theme-5-contextmenu"
  Send '{ESC}'
  Send '%h'; Send 'a'; Save "$theme-6-about"
  Send '{ESC}'
  $p.CloseMainWindow() | Out-Null
  if (-not $p.WaitForExit(5000)) { $p.Kill() }

  $p = Start-Process -PassThru "$Dir\SnugZipG.exe" "a -ad `"$data\new.7z`" `"$data\Notes`""
  Start-Sleep 2
  $p.Refresh()
  if ($p.MainWindowHandle) { [Shot]::SetForegroundWindow($p.MainWindowHandle) | Out-Null }
  $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
  $r = New-Object Shot+RECT
  [Shot]::GetWindowRect($p.MainWindowHandle, [ref]$r) | Out-Null
  [Shot]::MoveWindow($p.MainWindowHandle, 0, 0, $r.R - $r.L, $r.B - $r.T, $true) | Out-Null
  Save "$theme-7-add" ($r.R - $r.L) ($r.B - $r.T)
  $p.Kill()
}
Remove-Item -Recurse -Force $data
if ($lightParts) { throw "Light parts in the dark theme: $lightParts" }
