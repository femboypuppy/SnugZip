# Makes the portable ZIP and the installer from the files of tools\build.cmd
# usage: tools\package.ps1 -Arch x64|arm64 [-Iscc <path of ISCC.exe>]
param(
  [Parameter(Mandatory)][ValidateSet('x64', 'arm64')][string]$Arch,
  [string]$Iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$root = Split-Path $PSScriptRoot
$bin = "$root\dist\$Arch"
$out = "$root\dist\release"
$version = [regex]::Match((Get-Content -Raw "$root\CPP\7zip\UI\SnugZip\SnugZip.h"), 'SNUG_VERSION "([\d.]+)"').Groups[1].Value
New-Item -ItemType Directory -Force $out | Out-Null

Copy-Item -Recurse -Force "$root\packaging\Lang", "$root\packaging\SnugLang", "$root\packaging\7-zip.chm" $bin
Copy-Item -Force "$root\LICENSE" "$bin\License.txt"
Copy-Item -Force "$root\THIRD_PARTY_NOTICES.md" "$bin\ThirdPartyNotices.txt"
Copy-Item -Force "$root\DOC\copying.txt" "$bin\LGPL-2.1.txt"
Copy-Item -Force "$root\DOC\unRarLicense.txt" "$bin\unRarLicense.txt"

$zip = "$out\SnugZip-$version-$Arch-portable.zip"
Remove-Item -Force -ErrorAction Ignore $zip, "$bin\SnugZipMenu.*"
Compress-Archive "$bin\*" $zip

# the package for the Windows 11 context menu
$tmp = Join-Path ([IO.Path]::GetTempPath()) "snugzip-msix-$PID"
New-Item -ItemType Directory $tmp | Out-Null
Copy-Item -Recurse "$root\packaging\Assets" $tmp
(Get-Content -Raw "$root\packaging\AppxManifest.xml").Replace('@VERSION@', $version).Replace('@ARCH@', $Arch) |
  Set-Content -Encoding utf8 "$tmp\AppxManifest.xml"
$sdk = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.*\x64\makeappx.exe" |
  Sort-Object { [version]$_.Directory.Parent.Name } | Select-Object -Last 1 -ExpandProperty DirectoryName
$msix = "$bin\SnugZipMenu.msix"
& "$sdk\makeappx.exe" pack /o /nv /d $tmp /p $msix | Select-Object -Last 1
Remove-Item -Recurse $tmp

# Each build has a new certificate, and its private key is deleted here. So nobody can sign other packages with it.
$cert = New-SelfSignedCertificate -Type Custom -Subject 'CN=SnugZip community build' -KeyUsage DigitalSignature `
  -FriendlyName 'SnugZip context menu' -CertStoreLocation Cert:\CurrentUser\My -NotAfter (Get-Date).AddYears(10) `
  -TextExtension '2.5.29.37={text}1.3.6.1.5.5.7.3.3', '2.5.29.19={text}'
try { & "$sdk\signtool.exe" sign /q /fd SHA256 /sha1 $cert.Thumbprint $msix }
finally { Remove-Item "Cert:\CurrentUser\My\$($cert.Thumbprint)" -DeleteKey }
Copy-Item -Force "$root\packaging\SnugZipMenu.ps1" $bin

& $Iscc /Q "/DAppVersion=$version" "/DArch=$Arch" "$root\installer\SnugZip.iss"
Get-ChildItem $out
