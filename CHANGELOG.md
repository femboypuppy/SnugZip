# Changelog

SnugZip uses [Semantic Versioning](https://semver.org). The changes of 7-Zip itself are in [DOC/src-history.txt](DOC/src-history.txt).

## [1.6.0]

### Added
- A warning before an archive is extracted that unpacks to far more than its size, or does not fit on the disk.
- A warning before programs that are named like documents (`photo.jpg.exe`) are extracted.
- New archives: the strength of the password, and a button that suggests a strong one.
- New archives: "Check the archive afterwards".
- Linux: a Flatpak package, as a file on the releases page.

### Changed
- Windows: extracted files now keep the "from the internet" mark of their archive, unless you turn it off in Settings.

## [1.5.1]

### Added
- The words that 1.5.0 added ("More options", the search box, the colors and more) in 17 languages.
- Windows: a search box above the list, inside archives. It searches while you type.
- Windows: the preview pane shows the first page of PDF files and plays sound (Ctrl+P).
- Windows: preview also works in an archive inside of an archive.
- Linux: the window remembers its columns and whether it was maximized.

## [1.5.0]

### Added
- A black theme, and a choice of highlight colors.
- "Add to archive" shows only name, format and password. The other settings are behind "More options".
- Search inside archives: Ctrl+F finds names, also deep in folders.
- Windows: a preview pane for pictures and text (View > Preview Pane, Alt+P).
- Windows: screen readers can name the list of pages in Options and the preview.
- Linux: the window remembers the format, compression and folders you used last.
- Linux: the words that 7-Zip has translations for follow the language of your system. The other texts are English.

### Fixed
- Linux: "New archive" showed "&Archive:" with the "&".

### Removed
- The files for an Arch package in the AUR. It was never published. On Arch, use the `.tar.gz`.

## [1.4.0]

This version changes only Linux. The Windows program is the same as 1.3.0.

### Added
- Linux: a right-click menu in Dolphin and Nautilus with "Extract here", "Extract to…" and "Add to archive…".
- Linux: packages for Debian and Ubuntu (`.deb`) and Fedora (`.rpm`).
- Linux: the window makes `.tar.gz`, `.tar.xz` and `.tar.bz2`.
- Linux: files can be dragged out of the window.
- Linux: File > Open recent.

## [1.3.0]

### Added
- Files for an Arch package (AUR) and for winget, see BUILD.md.
- Pictures of the window on the GitHub page.
- SnugZip tells you when there is a newer version, on Windows and Linux. It asks GitHub once a day and installs nothing. You can turn it off: on Windows in Options > Appearance, on Linux in the Help menu.

## [1.2.0]

### Changed
- Linux: a new window, written for Linux with Qt 6. It follows the theme of the desktop, also dark mode of KDE Plasma. Wine is not needed any more.
- Linux: the ARM64 package has the window too.
- Linux: the package is much smaller.

### Added
- Linux: the files of an archive are shown as a tree, with arrows to open folders.
- Linux: a sidebar previews the selected picture, PDF, text or sound file.
- Linux: when you change a file that you opened from an archive, SnugZip asks to put it back into the archive.

### Removed
- Linux: the Windows window that ran with Wine, and with it two panels, the benchmark, translations and most settings in the window.
  After the update you can delete `~/.local/share/snugzip-wine`.

## [1.1.1]

### Fixed
- Linux: Chinese, Japanese and Korean letters were shown as boxes in the window. They need an installed font for these languages, for example Noto Sans CJK.

### Tests
- The extract, password, replace and progress windows are checked in the dark theme on Windows.
- The Linux package is also tested on Arch Linux, with its newer Wine.

## [1.1.0]

First public release, based on 7-Zip 26.06.

### Added
- Dark and light theme for all windows. By default it follows Windows.
- New toolbar, address bar, application icon and file type icons, sharp at any display scale.
- Settings window with a navigation list, and an Appearance page.
- Units for the Size and Packed Size columns: automatic, bytes, KB, MB, GB or TB, separately for each column.
- SnugZip in the first level of the Windows 11 context menu (installer only).
- "Opens with" column in File associations, and a link to the default apps of Windows.
- Installer and portable ZIP for x64 and ARM64.
- Packages for Linux: a native command line program for x64 and ARM64, and the window with Wine for x64.

### Changed
- The context menu is shorter: "Test archive", "CRC SHA" and the email items are off. You can turn them on in Options > Context menu.
- When you remove a file association, SnugZip restores the program that had it before.
- SnugZip has its own names, folder, settings, file types and context menu. It works next to an installed 7-Zip.
