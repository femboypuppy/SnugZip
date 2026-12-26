# Installs and uninstalls SnugZip silently, and checks that an installed 7-Zip doesn't change.
# It changes the computer: use it only on a test machine.
# usage: tests\installer.ps1 -Setup <setup.exe>
param([Parameter(Mandatory)][string]$Setup)
$ErrorActionPreference = 'Stop'
$dir = "$env:ProgramFiles\SnugZip"
$log = Join-Path ([IO.Path]::GetTempPath()) 'snugzip-setup.log'

function Get-OriginalState {
  $keys = 'HKLM\Software\7-Zip', 'HKCU\Software\7-Zip', 'HKLM\Software\Classes\7-Zip.7z',
    'HKLM\Software\Classes\CLSID\{23170F69-40C1-278A-1000-000100020000}',
    'HKLM\Software\Classes\*\shellex\ContextMenuHandlers\7-Zip', 'HKLM\Software\Classes\Directory\shellex',
    'HKLM\Software\Microsoft\Windows\CurrentVersion\Uninstall\7-Zip'
  foreach ($k in $keys) { "[$k]"; cmd /c "reg query `"$k`" /s 2>nul" | Where-Object { $_ -notmatch 'SnugZip|^\s*$|6E1B7A0C' } }
  Get-ChildItem -Recurse -File "$env:ProgramFiles\7-Zip" -ErrorAction Ignore | Get-FileHash | ForEach-Object { "$($_.Path) $($_.Hash)" }
}
function Get-Defaults {
  # the default programs for archives must not change without the user's choice
  foreach ($e in 'zip', '7z', 'rar', 'cab', 'iso') { "$e=" + [Microsoft.Win32.Registry]::GetValue("HKEY_CLASSES_ROOT\.$e", '', '') }
}
function Assert($Condition, $Text) { if ($Condition) { "ok $Text" } else { throw "FAILED: $Text" } }
function Get-Trusted { @(Get-ChildItem Cert:\LocalMachine\TrustedPeople | Where-Object Subject -like '*SnugZip*').Count }

$had7Zip = Test-Path "$env:ProgramFiles\7-Zip\7z.exe"
"7-Zip is installed: $had7Zip"
$before = (Get-OriginalState) -join "`n"
$defaults = (Get-Defaults) -join ' '

$p = Start-Process -PassThru $Setup "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /LOG=`"$log`""
if (-not $p.WaitForExit(5 * 60 * 1000)) {
  Get-Content $log -Tail 40
  Get-Process | Where-Object Name -match 'SnugZip|powershell|setup' | Format-Table Id, Name, MainWindowTitle, StartTime | Out-String
  throw 'setup did not end in 5 minutes'
}
if ($p.ExitCode) { Get-Content $log; throw "setup: $($p.ExitCode)" }
try {
  Assert (Test-Path "$dir\SnugZip.exe") 'installed'
  Assert (Test-Path "$dir\Lang\de.txt") 'translations'
  Assert ((Get-ItemProperty 'HKLM:\Software\RegisteredApplications').SnugZip) 'registered in Default apps'
  Assert (Test-Path -LiteralPath 'HKLM:\Software\Classes\*\shellex\ContextMenuHandlers\SnugZip') 'classic context menu'
  Assert (((Get-Defaults) -join ' ') -eq $defaults) 'default programs did not change'
  Assert (((Get-OriginalState) -join "`n") -eq $before) '7-Zip did not change after install'
  if ([Environment]::OSVersion.Version.Build -ge 22000) {
    Assert ((Get-Trusted) -eq 1) 'certificate'
    Assert (Get-AppxPackage -Name SnugZip.SnugZip) 'Windows 11 context menu package'
    # Windows starts the menu in a separate process. It fails, if the package or the DLL is wrong.
    $clsid = [Guid]'6E1B7A0C-52D4-4C1F-9B7E-3A5D0C8F41A2'
    Assert ([Activator]::CreateInstance([Type]::GetTypeFromCLSID($clsid))) 'Windows 11 context menu starts'
  }
} catch {
  Get-Content $log -Tail 30
  # Setup hides the errors of this script
  foreach ($a in 'Trust', 'Register') {
    & "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "$dir\SnugZipMenu.ps1" -Action $a 2>&1 | Out-String
  }
  throw
}

$p = Start-Process -PassThru -Wait "$dir\unins000.exe" '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART'
Assert ($p.ExitCode -eq 0) 'uninstall'
for ($i = 0; $i -lt 30 -and (Test-Path "$dir\SnugZip.exe"); $i++) { Start-Sleep 1 }
Assert (-not (Test-Path "$dir\SnugZip.exe")) 'files are removed'
Assert (-not (Test-Path 'HKLM:\Software\SnugZip')) 'registration is removed'
Assert (-not (Test-Path 'HKLM:\Software\Classes\SnugZip.7z')) 'file types are removed'
Assert (-not (Test-Path -LiteralPath 'HKLM:\Software\Classes\*\shellex\ContextMenuHandlers\SnugZip')) 'context menu is removed'
Assert ((Get-Trusted) -eq 0) 'certificate is removed'
Assert (-not (Get-AppxPackage -Name SnugZip.SnugZip)) 'package is removed'
Assert (((Get-Defaults) -join ' ') -eq $defaults) 'default programs did not change after uninstall'
Assert (((Get-OriginalState) -join "`n") -eq $before) '7-Zip did not change after uninstall'
