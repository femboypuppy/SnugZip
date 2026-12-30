#!/bin/bash
# Writes the files of the winget package, with the folders of github.com/microsoft/winget-pkgs.
# usage: tools/winget.sh <x64 setup.exe> <arm64 setup.exe> <output folder>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
version=$(sed -n 's/^#define SNUG_VERSION "\([0-9.]*\)".*/\1/p' "$root/CPP/7zip/UI/SnugZip/SnugZip.h")
id=femboypuppy.SnugZip
url=https://github.com/femboypuppy/SnugZip
out="$3/manifests/f/femboypuppy/SnugZip/$version"
mkdir -p "$out"
# from stdin, because with a Windows path sha256sum writes a "\" before the checksum
hash() { sha256sum < "$1" | cut -c1-64 | tr a-f A-F; }

# usage: manifest <type> <file name>    and the other lines on stdin
manifest() {
  local schema=$1
  { echo "# yaml-language-server: \$schema=https://aka.ms/winget-manifest.$schema.1.9.0.schema.json"
    echo "PackageIdentifier: $id"
    echo "PackageVersion: $version"
    cat
    echo "ManifestType: $schema"
    echo 'ManifestVersion: 1.9.0'
  } > "$out/$2"
}

manifest version "$id.yaml" <<END
DefaultLocale: en-US
END

manifest installer "$id.installer.yaml" <<END
MinimumOSVersion: 10.0.0.0
InstallerType: inno
Scope: machine
ElevationRequirement: elevatesSelf
ProductCode: '{B5C0E6F2-8B0B-4B57-9C64-0B1D7E3F2A90}_is1'
Installers:
- Architecture: x64
  InstallerUrl: $url/releases/download/v$version/SnugZip-$version-x64-setup.exe
  InstallerSha256: $(hash "$1")
- Architecture: arm64
  InstallerUrl: $url/releases/download/v$version/SnugZip-$version-arm64-setup.exe
  InstallerSha256: $(hash "$2")
END

manifest defaultLocale "$id.locale.en-US.yaml" <<END
PackageLocale: en-US
Publisher: SnugZip contributors
PublisherUrl: $url
PublisherSupportUrl: $url/issues
PackageName: SnugZip
PackageUrl: $url
License: LGPL-2.1-or-later with unRAR restriction
LicenseUrl: $url/blob/main/LICENSE
ShortDescription: File archiver with the compression of 7-Zip, a dark theme and a Windows 11 context menu
Description: |-
  SnugZip is an unofficial fork of 7-Zip. It installs next to 7-Zip and changes nothing of it.
  On Windows 11, Setup adds the SnugZip certificate to "Trusted People" of the computer, because Windows
  requires a signed package for the context menu. Uninstall removes it.
ReleaseNotesUrl: $url/releases/tag/v$version
Tags:
- 7z
- 7zip
- archive
- compression
- rar
- zip
END
echo "$out"
