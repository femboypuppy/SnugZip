# Makes pictures of the main windows in both themes. usage: tests\screenshots.ps1 -Dir <program dir> -Out <dir>
param([Parameter(Mandatory)][string]$Dir, [Parameter(Mandatory)][string]$Out)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Shot {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int t, bool r);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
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

function Save($Name) {
  Start-Sleep -Milliseconds 900
  $b = New-Object System.Drawing.Bitmap 1000, 700
  $g = [System.Drawing.Graphics]::FromImage($b)
  $g.CopyFromScreen(0, 0, 0, 0, $b.Size)
  $b.Save("$Out\$Name.png")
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
  Save "$theme-7-add"
  $p.Kill()
}
Remove-Item -Recurse -Force $data
