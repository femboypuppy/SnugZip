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
| `SnugZip-…-linux-x64.deb` | Debian, Ubuntu, Mint and others with `apt` |
| `SnugZip-…-linux-x64.rpm` | Fedora and others with `dnf` |
| `SnugZip-…-linux-x64.flatpak` | Systems with Flatpak: `flatpak install --user SnugZip-…-linux-x64.flatpak`. It adds no entries to the menus of the file manager, and does not update itself |
| `SnugZip-…-linux-x64.tar.gz` | All others, also Arch. It installs for your user, without root |

Each one also comes as `arm64`, for example for a Raspberry Pi.

The Windows files have no commercial signature, so SmartScreen can show a warning. Compare them with `SHA256SUMS.txt`. See [SECURITY.md](SECURITY.md).

## Linux

- `.deb`: `sudo apt install ./SnugZip-…-linux-x64.deb`. `sudo apt remove snugzip` removes it.
- `.rpm`: `sudo dnf install ./SnugZip-…-linux-x64.rpm`. `sudo dnf remove snugzip` removes it.
- `.tar.gz`: unpack it, and run `./install.sh` in its folder. `./install.sh --uninstall` removes it. Use only one of these three ways.

- `snugz` is the command line program. It has the same commands as `7z`.
- `snugzip`, or SnugZip in the application menu, opens the window. It needs Qt 6: `qt6-base` (Arch) or `libqt6widgets6` and `libqt6network6` (Debian, Ubuntu). KDE Plasma has it already.

Both are native Linux programs and need glibc 2.35 or later (Ubuntu 22.04, Debian 12, Fedora 36). Wine is not needed.

The window is made for Linux, so it is not the same as the Windows one. It follows the theme of your desktop. It opens, extracts, makes and tests archives, adds and deletes files, and asks for passwords. Right-click the title "Size" or "Packed size" to choose units.
The files are shown as a tree. The sidebar (F9) previews the selected picture, PDF, text or sound file. PDF needs `poppler` (Arch) or `poppler-utils` (Debian, Ubuntu), and sound needs `ffmpeg` or PipeWire. Most desktops have them already.
The search box (Ctrl+F) finds files by name, also deep in folders. In the View menu you can choose a highlight color and a black background. The window remembers the format and folders you used last. The words that 7-Zip has translations for follow the language of your system; the rest is English.
You can drag files out of the window into a folder, and File > Open recent has the last archives. It makes 7z, ZIP, TAR, TAR.GZ, TAR.XZ and TAR.BZ2.
In Dolphin (KDE) and Nautilus (GNOME), the right-click menu has SnugZip: "Extract here", "Extract to…" and "Add to archive…". Nautilus needs `python-nautilus` (Arch), `nautilus-python` (Fedora) or `python3-nautilus` (Debian, Ubuntu), and a new login after you install.
A file that you open from an archive goes to your Linux program. After you save it there, go back to SnugZip (before you close it), and it asks to put the new version into the archive.

Not in the Linux window yet:

- The benchmark, two panels and most settings. The command line has the benchmark: `snugz b`.
- Changing a compressed tar file.

## What is different from 7-Zip on Windows

- **Dark, light and black theme** in all windows, with a choice of highlight colors. It follows Windows, or you choose.
- **Preview pane** (Alt+P): see a picture, a text file or the first page of a PDF next to the list, and play sound (Ctrl+P).
- **Search inside archives** (Ctrl+F): type in the box above the list to find a file by a part of its name, also deep in folders.
- **Safety warnings:** SnugZip asks before it extracts an archive that is far bigger than it looks, or programs named like documents. New archives show how strong the password is and can be checked right after.
- **Simple "Add to archive"**: name, format and password. The other settings are behind "More options".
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
