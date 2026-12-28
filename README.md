<p align="center"><img src="assets/logo.png" width="128" alt="SnugZip logo"></p>

# SnugZip

SnugZip is a file archiver for Windows and Linux with a dark theme, new icons and a modern look. Inside, it is [7-Zip](https://www.7-zip.org) 26.06:
the same formats, compression, encryption and speed.

> SnugZip is an **unofficial, independent fork**. The author of 7-Zip, Igor Pavlov, doesn't make or support it.
> The original source is at <https://github.com/ip7z/7zip>.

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
| `SnugZip-…-linux-x64.tar.gz` | Most computers: the window and the command line |
| `SnugZip-…-linux-arm64.tar.gz` | ARM64, for example Raspberry Pi: only the command line |

The Windows files have no commercial signature, so SmartScreen can show a warning. Compare them with `SHA256SUMS.txt`. See [SECURITY.md](SECURITY.md).

## Linux

Unpack the file, and run `./install.sh` in its folder. It installs SnugZip for your user, without root. `./install.sh --uninstall` removes it.

- `snugz` is the command line program. It is a native Linux program, and has the same commands as `7z`. It needs glibc 2.35 or later (Ubuntu 22.04, Debian 12, Fedora 36).
- `snugzip`, or SnugZip in the application menu, opens the window. **It is the Windows program, and needs [Wine](https://www.winehq.org)**: install the package `wine` first.
  The first start takes up to a minute.

The window follows the dark or light style and the font of your desktop, and it opens files with your Linux programs. These things don't work:

- There are no items in the context menu of the file manager. Use "Open with".
- When you change a file that you opened from an archive, SnugZip doesn't put it back into the archive. Use F4 (Edit) for text files.
- Chinese, Japanese and Korean letters need a font for these languages, for example `noto-fonts-cjk` (Arch) or `fonts-noto-cjk` (Debian, Ubuntu). Without one they are shown as boxes.

## What is different from 7-Zip

- **Dark and light theme** in all windows. It follows Windows, or you choose.
- **New toolbar and icons** that stay sharp on high-resolution displays.
- **Windows 11 context menu**: SnugZip is in the first level, not behind "Show more options".
- **Size units**: show Size and Packed Size as bytes, KB, MB, GB, TB or automatically, each column separately.
- **Clear file associations**: see which program really opens each type. When you remove SnugZip from a type, the earlier program comes back.
- **New settings window** with everything in one list.
- **Works next to 7-Zip**: own folder, settings, file types and context menu. It changes nothing of an installed 7-Zip.

Everything else is as you know it: keyboard shortcuts, two panels, benchmark, all compression options, translations and the `7z` command line.

## Formats

- **Pack and unpack:** 7z, ZIP, TAR, GZIP, BZIP2, XZ, WIM
- **Unpack only:** RAR, ISO, CAB, ZSTD, ARJ, CPIO, DEB, RPM, DMG, VHD, VHDX, VMDK, NTFS, FAT, EXT, MSI, NSIS, LZH, LZMA and more

## Build and contribute

See [BUILD.md](BUILD.md) and [CONTRIBUTING.md](CONTRIBUTING.md). All changes from 7-Zip are listed in [MODIFICATIONS.md](MODIFICATIONS.md).

## License

GNU LGPL 2.1 or later. Some parts have a BSD license, and the RAR decoder has the unRAR restriction: nobody may use it to make a RAR archiver.
See [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

7-Zip Copyright (C) 1999-2026 Igor Pavlov. SnugZip changes Copyright (C) 2026 SnugZip contributors.
