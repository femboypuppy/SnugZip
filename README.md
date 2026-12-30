<p align="center"><img src="assets/logo.png" width="128" alt="SnugZip logo"></p>

# SnugZip

SnugZip is a file archiver for Windows and Linux with a dark theme, new icons and a modern look. Inside, it is [7-Zip](https://www.7-zip.org) 26.06:
the same formats, compression, encryption and speed.

> SnugZip is an **unofficial, independent fork**. The author of 7-Zip, Igor Pavlov, doesn't make or support it.
> The original source is at <https://github.com/ip7z/7zip>.

| Windows, light | Windows, dark |
|---|---|
| ![The window on Windows, light](docs/screenshots/windows-light.png) | ![The window on Windows, dark](docs/screenshots/windows-dark.png) |
| **Linux, light** | **Linux, dark** |
| ![The window on Linux, light, with the preview of a picture](docs/screenshots/linux-light.png) | ![The window on Linux, dark, with the preview of a picture](docs/screenshots/linux-dark.png) |

## Download

Get it from [Releases](https://github.com/femboypuppy/SnugZip/releases), for Windows 10 and 11:

| File | For |
|---|---|
| `SnugZip-…-x64-setup.exe` | Most computers |
| `SnugZip-…-arm64-setup.exe` | Windows on ARM |
| `SnugZip-…-portable.zip` | No installation. It has no Windows 11 context menu, and it keeps settings in the registry of the user |

For Linux:

| File | For |
|---|---|
| `SnugZip-…-linux-x64.tar.gz` | Most computers |
| `SnugZip-…-linux-arm64.tar.gz` | ARM64, for example Raspberry Pi |

The Windows files have no commercial signature, so SmartScreen can show a warning. Compare them with `SHA256SUMS.txt`. See [SECURITY.md](SECURITY.md).

## Linux

Unpack the file, and run `./install.sh` in its folder. It installs SnugZip for your user, without root. `./install.sh --uninstall` removes it.

- `snugz` is the command line program. It has the same commands as `7z`.
- `snugzip`, or SnugZip in the application menu, opens the window. It needs Qt 6: `qt6-base` (Arch) or `libqt6widgets6` and `libqt6network6` (Debian, Ubuntu). KDE Plasma has it already.

Both are native Linux programs and need glibc 2.35 or later (Ubuntu 22.04, Debian 12, Fedora 36). Wine is not needed.

The window is made for Linux, so it is not the same as the Windows one. It follows the theme of your desktop. It opens, extracts, makes and tests archives, adds and deletes files, and asks for passwords. Right-click the title "Size" or "Packed size" to choose units.
The files are shown as a tree. The sidebar (F9) previews the selected picture, PDF, text or sound file. PDF needs `poppler` (Arch) or `poppler-utils` (Debian, Ubuntu), and sound needs `ffmpeg` or PipeWire. Most desktops have them already.
A file that you open from an archive goes to your Linux program. After you save it there, go back to SnugZip (before you close it), and it asks to put the new version into the archive.

Not in the Linux window yet:

- The benchmark, two panels, translations and most settings. The command line has the benchmark: `snugz b`.
- Making `.tar.gz` and other compressed tar files. You can open and extract them.
- Changing a compressed tar file.
- Items in the context menu of the file manager. Use "Open with".

## What is different from 7-Zip on Windows

- **Dark and light theme** in all windows. It follows Windows, or you choose.
- **New toolbar and icons** that stay sharp on high-resolution displays.
- **Windows 11 context menu**: SnugZip is in the first level, not behind "Show more options".
- **Size units**: show Size and Packed Size as bytes, KB, MB, GB, TB or automatically, each column separately.
- **Clear file associations**: see which program really opens each type. When you remove SnugZip from a type, the earlier program comes back.
- **New settings window** with everything in one list.
- **Works next to 7-Zip**: own folder, settings, file types and context menu. It changes nothing of an installed 7-Zip.

Everything else is as you know it: keyboard shortcuts, two panels, benchmark, all compression options, translations and the `7z` command line.

## New versions

SnugZip asks GitHub at most once a day if there is a newer version, and tells you. It downloads and installs nothing, and sends nothing about you or your files. Turn it off on Windows in Options > Appearance, on Linux in the Help menu.

## Formats

- **Pack and unpack:** 7z, ZIP, TAR, GZIP, BZIP2, XZ, WIM
- **Unpack only:** RAR, ISO, CAB, ZSTD, ARJ, CPIO, DEB, RPM, DMG, VHD, VHDX, VMDK, NTFS, FAT, EXT, MSI, NSIS, LZH, LZMA and more

## Build and contribute

See [BUILD.md](BUILD.md) and [CONTRIBUTING.md](CONTRIBUTING.md). All changes from 7-Zip are listed in [MODIFICATIONS.md](MODIFICATIONS.md).

## License

GNU LGPL 2.1 or later. Some parts have a BSD license, and the RAR decoder has the unRAR restriction: nobody may use it to make a RAR archiver.
See [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

7-Zip Copyright (C) 1999-2026 Igor Pavlov. SnugZip changes Copyright (C) 2026 SnugZip contributors.
