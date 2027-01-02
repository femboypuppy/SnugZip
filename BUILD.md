# Building SnugZip

You need Windows 10 or 11 and Visual Studio 2022 or later (Build Tools are enough) with "Desktop development with C++" and a Windows SDK.
For ARM64, add the "MSVC ARM64 build tools" and "C++ Clang tools for Windows".

```bat
tools\build.cmd x64
```

The programs go to `dist\x64`. Use `arm64` for ARM64. The script calls the original `nmake` makefiles of 7-Zip, so you can also build one program:

```bat
cd CPP\7zip\UI\FileManager
nmake PLATFORM=x64
```

## Tests

```powershell
tests\smoke.ps1 -Dir dist\x64
```

`tests\installer.ps1` installs and removes SnugZip. Use it only on a test machine.

## Installer and portable ZIP

Install [Inno Setup](https://jrsoftware.org/isdl.php) 6.6 or later, then:

```powershell
tools\package.ps1 -Arch x64
```

The files go to `dist\release`.

## Linux

You need `make`, `g++`, `cmake` and the development files of Qt 6 (`qt6-base` on Arch, `qt6-base-dev` on Debian and Ubuntu).
This makes the packages with the command line program and the window for your computer in `dist/release` (the `.deb` and `.rpm` need `dpkg-deb` and `rpmbuild`):

```bash
tools/package_linux.sh
```

The window is in `CPP/7zip/UI/SnugZipQt`. It does its work with `snugz`, and the script also tests how it uses it.
`tests/linux.sh <package>` tests the package in a temporary folder.

The Flatpak package needs `flatpak-builder`, `elfutils` and the Flathub remote, from where it gets the KDE runtime:

```bash
flatpak-builder --user --install-deps-from=flathub --repo=repo build packaging/linux/flatpak/io.github.femboypuppy.SnugZip.yml
```
```bash
flatpak build-bundle repo SnugZip.flatpak io.github.femboypuppy.SnugZip
```

`tests/flatpak.sh` tests it. The number of each release also goes into `io.github.femboypuppy.SnugZip.metainfo.xml`.

## Icons

`assets/make_icons.py` makes all icons from its own drawings. It needs Python 3 with Pillow, and `rsvg-convert`.

## Release

1. Set the version in `CPP/7zip/UI/SnugZip/SnugZip.h`, and describe it in `CHANGELOG.md`.
2. On GitHub, open Actions > Release > Run workflow, with the branch `main`. Or push the tag `v<version>`. GitHub Actions builds and tests everything, and publishes the release with checksums and the source archive.

After the release, winget needs the new version. This needs your own account:

- **winget** (Windows): the release has `SnugZip-<version>-winget.zip`. Unpack it into your fork of <https://github.com/microsoft/winget-pkgs> (it has the same folders), and open a pull request. The website of GitHub can upload the three files.
