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
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int command);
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
  # the ARM runner opens a terminal on its own. Closing it would end the job on windows-2025
  if ($front -ne $p.Id -and (Get-Process -Id $front).Name -eq 'WindowsTerminal') {
    [Shot]::ShowWindow([Shot]::GetForegroundWindow(), 6 <# SW_MINIMIZE #>) | Out-Null
    [Shot]::SetForegroundWindow($Hwnd) | Out-Null
    Start-Sleep -Milliseconds 900
    $front = Get-FrontProcessId
  }
  if ($front -ne $p.Id) {
    if ($p.HasExited) { "the program ended with code {0:X}" -f $p.ExitCode | Out-Host }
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
  if ($Name -like 'dark*' -or $Name -like 'black*') {
    if ($light -gt 0.35) {
      $script:lightParts += $Name
      for ($y = [Math]::Max($top - 16, 0); $y -lt $top + 24; $y += 3) {
        "  y=$y " + ((20, 100, 200, 300, 500 | Where-Object { $_ -lt $b.Width } | ForEach-Object { "x=$_ " + $b.GetPixel($_, $y).Name }) -join '  ') | Out-Host
      }
    }
  }
  $g.Dispose(); $b.Dispose()
}
function Send($Keys) { [System.Windows.Forms.SendKeys]::SendWait($Keys); Start-Sleep -Milliseconds 700 }

function Set-Front($p, $Hwnd = $p.MainWindowHandle) {
  [Shot]::SetForegroundWindow($Hwnd) | Out-Null
  Start-Sleep -Milliseconds 500
  # Esc closes the Start and Search panels, and after a key Windows lets this script change the front window
  for ($i = 0; $i -lt 10 -and (Get-FrontProcessId) -ne $p.Id; $i++) {
    Send '{ESC}'
    [Shot]::SetForegroundWindow($Hwnd) | Out-Null
    Start-Sleep -Milliseconds 500
  }
}

# waits for the main window. IntPtr.Zero is true in PowerShell, so it needs the comparison
function Start-App($Exe, $Arguments) {
  $p = Start-Process -PassThru "$Dir\$Exe" $Arguments
  for ($i = 0; $i -lt 60 -and $p.MainWindowHandle -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 250; $p.Refresh() }
  Set-Front $p
  $p
}

$key = 'HKCU:\Software\SnugZip\FM'
New-Item -Force $key | Out-Null
# no question about a newer version in the pictures, for example when this is an older branch
Set-ItemProperty $key UpdateSeen 0xFFFFFF -Type DWord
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
# The black theme with a chosen color, the preview pane, the search and the simple "Add to archive" window
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Dlg {
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern uint GetDlgItemTextW(IntPtr h, int id, System.Text.StringBuilder s, int n);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindWindowExW(IntPtr parent, IntPtr after, string cls, string title);
  public static IntPtr FindList(IntPtr h) {
    IntPtr list = FindWindowExW(h, IntPtr.Zero, "SysListView32", null);
    for (IntPtr c = IntPtr.Zero; list == IntPtr.Zero && (c = FindWindowExW(h, c, null, null)) != IntPtr.Zero;)
      list = FindList(c);
    return list;
  }
}
'@
$namesFailed = @()
function Check-Names($Title, $Hwnd) {
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$PSScriptRoot\control-names.ps1" -Hwnd ([long]$Hwnd) -Title $Title | Out-Host
  if ($LASTEXITCODE) { $script:namesFailed += $Title }
  Set-Front $p $Hwnd # on the ARM64 runner, a terminal can come to the front meanwhile
}
function Count-Pixels($Path, $Test) {
  $b = New-Object System.Drawing.Bitmap $Path
  $n = 0
  for ($y = 0; $y -lt $b.Height; $y += 2) { for ($x = 0; $x -lt $b.Width; $x += 2) { if (& $Test $b.GetPixel($x, $y)) { $n++ } } }
  $b.Dispose()
  $n
}

$picture = New-Object System.Drawing.Bitmap 200, 150
[System.Drawing.Graphics]::FromImage($picture).Clear([System.Drawing.Color]::FromArgb(255, 0, 0))
$picture.Save("$data\zz-red.png")
& "$Dir\7z.exe" a "$data\backup.7z" "$data\zz-red.png" | Out-Null
# a picture in an archive inside of the archive, a PDF page that is all blue, and a sound
Copy-Item "$data\zz-red.png" "$data\inner.png"
& "$Dir\7z.exe" a "$data\zzn.zip" "$data\inner.png" | Out-Null
$objects = '<< /Type /Catalog /Pages 2 0 R >>', '<< /Type /Pages /Kids [3 0 R] /Count 1 >>',
  '<< /Type /Page /Parent 2 0 R /MediaBox [0 0 200 150] /Contents 4 0 R >>',
  "<< /Length 25 >>`nstream`n0 0 1 rg 0 0 200 150 re f`nendstream"
$pdf = "%PDF-1.4`n"
$offsets = @()
for ($i = 0; $i -lt $objects.Count; $i++) { $offsets += $pdf.Length; $pdf += "$($i + 1) 0 obj`n$($objects[$i])`nendobj`n" }
$xref = $pdf.Length
$pdf += "xref`n0 5`n0000000000 65535 f `n" + (($offsets | ForEach-Object { '{0:D10} 00000 n ' -f $_ }) -join "`n") +
  "`ntrailer`n<< /Size 5 /Root 1 0 R >>`nstartxref`n$xref`n%%EOF`n"
[IO.File]::WriteAllText("$data\zzp.pdf", $pdf, [Text.Encoding]::ASCII)
$samples = 8000
$wav = New-Object IO.BinaryWriter ([IO.File]::Create("$data\zzs.wav"))
$wav.Write([char[]]'RIFF'); $wav.Write([int](36 + $samples)); $wav.Write([char[]]'WAVEfmt '); $wav.Write([int]16)
$wav.Write([int16]1); $wav.Write([int16]1); $wav.Write([int]8000); $wav.Write([int]8000); $wav.Write([int16]1); $wav.Write([int16]8)
$wav.Write([char[]]'data'); $wav.Write([int]$samples); $wav.Write((New-Object byte[] $samples)); $wav.Close()
& "$Dir\7z.exe" a "$data\backup.7z" "$data\zzn.zip" "$data\zzp.pdf" "$data\zzs.wav" | Out-Null
Set-ItemProperty $key Theme 3 -Type DWord
Set-ItemProperty $key Accent 4 -Type DWord
Set-ItemProperty $key Preview 1 -Type DWord
(New-Object -ComObject Shell.Application).MinimizeAll()
Start-Sleep 1
# the runner sometimes opens this window of Windows on its own, and it takes the keys
Stop-Process -Name SystemPropertiesPerformance -Force -ErrorAction Ignore
$p = Start-App SnugZip.exe "`"$data\backup.7z`""
$h = $p.MainWindowHandle
Send 'zz-'
Start-Sleep 3
Save 'black-1-preview' $h
$red = Count-Pixels "$Out\black-1-preview.png" { param($c) $c.R -gt 240 -and $c.G -lt 15 -and $c.B -lt 15 }
"red pixels in the preview: $red" | Out-Host
if ($red -lt 1000) { throw 'the preview pane does not show the picture' }
$purple = Count-Pixels "$Out\black-1-preview.png" { param($c) $c.R -eq 0x82 -and $c.G -eq 0x50 -and $c.B -eq 0xDF }
"pixels in the chosen color: $purple" | Out-Host
if ($purple -lt 5) { throw 'the selected row has no mark in the chosen color' }
Check-Names 'main window' $h
Start-Sleep 2
Send 'zzp'
Start-Sleep 3
Save 'black-1-pdf' $h
$blue = Count-Pixels "$Out\black-1-pdf.png" { param($c) $c.B -gt 240 -and $c.R -lt 15 -and $c.G -lt 15 }
"blue pixels of the PDF page: $blue" | Out-Host
if ($blue -lt 1000) { throw 'the preview pane does not show the PDF page' }
Start-Sleep 2
Send 'zzs'
Start-Sleep 3
Save 'black-1-sound' $h
Check-Names 'main window with a sound' $h
Send '^p'; Send '^p'
Start-Sleep 2
Send 'zzn'
Send '{ENTER}'
Start-Sleep 2
Send 'i'
Start-Sleep 3
Save 'black-1-inner' $h
$red = Count-Pixels "$Out\black-1-inner.png" { param($c) $c.R -gt 240 -and $c.G -lt 15 -and $c.B -lt 15 }
"red pixels of the picture in the inner archive: $red" | Out-Host
if ($red -lt 1000) { throw 'no preview in an archive inside of an archive' }
Send '{BACKSPACE}'
Stop-Process -Name SystemPropertiesPerformance -Force -ErrorAction Ignore
Send '^f'
Send 'todo'
Start-Sleep 2
Save 'black-2-search' $h
$rows = [Dlg]::SendMessageW([Dlg]::FindList($h), 0x1004 <# LVM_GETITEMCOUNT #>, [IntPtr]::Zero, [IntPtr]::Zero)
"rows after the search: $rows" | Out-Host
if ([int]$rows -ne 1) { throw "the search shows $rows rows, not 1" }
Send '%t'; Send 'o'; Save 'black-3-appearance' $h
Check-Names 'options' ([Shot]::GetForegroundWindow())
Send '{ESC}'
$p.Kill(); $p.WaitForExit()

Remove-Item -ErrorAction Ignore "HKCU:\Software\SnugZip\FM\CompressExpert"
Remove-ItemProperty $key CompressExpert -ErrorAction Ignore
$p = Start-App SnugZipG.exe "a -ad `"$data\new.7z`" `"$data\Notes`""
$dialog = [Shot]::GetForegroundWindow()
Save 'black-4-add' $dialog
$r = New-Object Shot+RECT; [Shot]::GetWindowRect($dialog, [ref]$r) | Out-Null; $simple = $r.B - $r.T
Check-Names 'add to archive' $dialog
[Dlg]::SendMessageW([Dlg]::GetDlgItem($dialog, 14700), 0x00F5 <# BM_CLICK #>, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
Save 'black-5-add-all' $dialog
[Shot]::GetWindowRect($dialog, [ref]$r) | Out-Null
"height of Add to archive: $simple, with all options $($r.B - $r.T)" | Out-Host
if ($r.B - $r.T -le $simple) { throw 'More options does not make the window bigger' }
# a suggested password is strong, and the new archive is read back
[Dlg]::SendMessageW([Dlg]::GetDlgItem($dialog, 14702), 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
$text = New-Object System.Text.StringBuilder 64
[Dlg]::GetDlgItemTextW($dialog, 14701, $text, 64) | Out-Null
"strength of the suggested password: $text" | Out-Host
if ("$text" -notin 'Good', 'Strong') { throw "the suggested password is not strong: $text" }
Save 'black-5-password' $dialog
[Dlg]::SendMessageW([Dlg]::GetDlgItem($dialog, 14703), 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
[Dlg]::SendMessageW([Dlg]::GetDlgItem($dialog, 1), 0x00F5, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
Start-Sleep 5
if ($p.HasExited) { throw 'the new archive was not checked' }
Save 'black-5-checked' ([Shot]::GetForegroundWindow())
Set-ItemProperty $key CompressCheck 0 -Type DWord
$p.Kill(); $p.WaitForExit()
Set-ItemProperty $key Preview 0 -Type DWord
# the words of SnugZip in German
Set-ItemProperty HKCU:\Software\SnugZip Lang de
$p = Start-App SnugZipG.exe "a -ad `"$data\new.7z`" `"$data\Notes`""
$dialog = [Shot]::GetForegroundWindow()
Save 'black-6-german' $dialog
$text = New-Object System.Text.StringBuilder 64
[Dlg]::GetDlgItemTextW($dialog, 14700, $text, 64) | Out-Null
"the button in German: $text" | Out-Host
if ("$text" -notin 'Mehr Optionen', 'Weniger Optionen') { throw "the button is not in German: $text" }
$p.Kill(); $p.WaitForExit()
Remove-ItemProperty HKCU:\Software\SnugZip Lang
# programs named like documents are not extracted without a "Yes"
New-Item -ItemType Directory "$data\bad" | Out-Null
'echo no' | Set-Content "$data\bad\photo.jpg.cmd"
& "$Dir\7z.exe" a "$data\bad.7z" "$data\bad\photo.jpg.cmd" | Out-Null
$p = Start-Process -PassThru "$Dir\SnugZipG.exe" "x `"$data\bad.7z`" -o`"$data\badout`""
Start-Sleep 4
Set-Front $p ([Shot]::GetForegroundWindow())
Save 'black-7-warning' ([Shot]::GetForegroundWindow())
Send '{ENTER}' # "No" is the button that Enter presses
if (-not $p.WaitForExit(15000)) { throw 'the warning did not close' }
if (Test-Path "$data\badout\photo.jpg.cmd") { throw 'extracted without a yes' }
# files keep the "from the internet" mark of their archive, also from the file manager
New-Item -ItemType Directory "$data\marked", "$data\markout" | Out-Null
'hello' | Set-Content "$data\marked\page.txt"
& "$Dir\7z.exe" a "$data\marked.7z" "$data\marked\page.txt" | Out-Null
Set-Content "$data\marked.7z" -Stream Zone.Identifier -Value "[ZoneTransfer]`r`nZoneId=3"
$p = Start-App SnugZip.exe "`"$data\marked.7z`""
Send 'page'
Send '{F5}'
Send '^a'
Send ("$data\markout\" -replace '[+^%~(){}\[\]]', '{$0}') # these mean other keys
Send '{ENTER}'
Start-Sleep 3
$mark = Get-Content "$data\markout\page.txt" -Stream Zone.Identifier -ErrorAction SilentlyContinue
"mark of the extracted file: $mark" | Out-Host
if ("$mark" -notmatch 'ZoneId=3') { throw 'the extracted file has no internet mark' }
$p.Kill(); $p.WaitForExit()
if ($namesFailed) { throw "the screen reader check failed for: $($namesFailed -join ', ')" }

Remove-Item -Recurse -Force $data
if ($lightParts) { throw "Light parts in the dark theme: $lightParts" }
