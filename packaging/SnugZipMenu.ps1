# Adds SnugZip to the first level of the Windows 11 context menu, or removes it.
#   Trust, Untrust       - need administrator rights. Untrust also removes the menu for all users. The package is signed with a self-signed certificate, and
#                          Windows accepts it only if the certificate is in "Trusted People" of the computer.
#                          The private key of that certificate was deleted after the build.
#   Register, Unregister - for the current user
param(
  [Parameter(Mandatory)][ValidateSet('Trust', 'Untrust', 'Register', 'Unregister')][string]$Action
)
$ErrorActionPreference = 'Stop'
# PowerShell 7 passes on its own module path, and its modules don't load in Windows PowerShell
$env:PSModulePath = "$PSHOME\Modules"
$package = Join-Path $PSScriptRoot 'SnugZipMenu.msix'
$name = 'SnugZip.SnugZip'
$subject = 'CN=SnugZip community build'

function Open-Store {
  $store = New-Object System.Security.Cryptography.X509Certificates.X509Store 'TrustedPeople', 'LocalMachine'
  $store.Open('ReadWrite')
  $store
}
function Remove-Trust($store) {
  # all versions of SnugZip use this subject, each build has its own certificate
  foreach ($c in @($store.Certificates | Where-Object Subject -eq $subject)) { $store.Remove($c) }
}

switch ($Action) {
  'Trust' {
    $cert = (Get-AuthenticodeSignature -LiteralPath $package).SignerCertificate
    if (-not $cert -or $cert.Subject -ne $subject) { throw "Unexpected signature of $package" }
    $store = Open-Store
    Remove-Trust $store
    $store.Add($cert)
    $store.Close()
  }
  'Untrust' {
    Get-AppxPackage -AllUsers -Name $name | Remove-AppxPackage -AllUsers
    $store = Open-Store
    Remove-Trust $store
    $store.Close()
  }
  'Register' {
    # another build with the same version number can't replace the package
    Get-AppxPackage -Name $name | Remove-AppxPackage
    Add-AppxPackage -Path $package -ExternalLocation $PSScriptRoot
  }
  'Unregister' {
    Get-AppxPackage -Name $name | Remove-AppxPackage
  }
}
