# Changes from 7-Zip

SnugZip 1.1.0 is based on the unchanged source of **7-Zip 26.06** (tag `26.06` of <https://github.com/ip7z/7zip>).
All changes were made in December 2026. Each changed text file also has a dated notice near its top.

See every change with:

```
git fetch https://github.com/ip7z/7zip tag 26.06
git diff 26.06 -- C CPP Asm DOC
```

`C`, `Asm`, `CPP/7zip/Compress`, `CPP/7zip/Crypto` and the archive handlers are **not changed**. Archives are made and read by the original 7-Zip code.

| Date | Area | Change |
|---|---|---|
| 2026-12-26 | `CPP/7zip/UI/SnugZip` (new) | Themes, settings window, Appearance page, size units, registration for Windows "Default apps", Windows 11 menu switch, icons |
| 2026-12-26 | `CPP/7zip/UI/FileManager` | Own names and registry keys, new toolbar and address bar, size units in columns, safer file associations, About window |
| 2026-12-26 | `CPP/7zip/UI/GUI`, `CPP/7zip/UI/Common`, `CPP/7zip/UI/Console` | Own names and registry keys, themes in dialogs, version text, fewer context menu items by default |
| 2026-12-26 | `CPP/7zip/UI/Explorer` | Own CLSIDs and handler names, Windows 11 menu, sharp menu icon |
| 2026-12-26 | `CPP/Windows/Control` | Two hooks (only with `SNUGZIP` defined): themes for dialogs, and the new settings window |
| 2026-12-26 | `CPP/7zip/Archive/Icons/*.ico` | All file type icons were replaced with new artwork |
| 2026-12-26 | `CPP/7zip/GuiCommon.rc`, `CPP/7zip/7zip.mak`, `CPP/7zip/Bundles` | Dialog font, build rules, version information |
| 2026-12-27 | `CPP/7zip/UI/SnugZip`, `CPP/7zip/UI/FileManager/BrowseDialog2.cpp` | On Linux with Wine: colors for the parts that Wine draws, and files open in Linux programs |
| 2026-12-27 | `packaging/linux` (new) | Start script, installer and menu entry for Linux |
| 2026-12-30 | `CPP/7zip/UI/SnugZip`, `CPP/7zip/UI/FileManager` | Notice about a newer version, with a setting to turn it off |
| 2027-01-01 | `CPP/7zip/UI/SnugZip`, `CPP/7zip/UI/FileManager`, `CPP/7zip/UI/GUI` | Black theme and highlight colors, preview pane, search inside archives, shorter "Add to archive" window |
| 2027-01-02 | `CPP/7zip/UI/Common`, `CPP/7zip/UI/FileManager`, `CPP/7zip/UI/GUI`, `CPP/7zip/UI/SnugZip` | Warnings before extracting, password strength, check after packing, internet mark kept by default |
| 2027-01-02 | `CPP/7zip/UI/SnugZip`, `CPP/7zip/UI/FileManager`, `packaging/SnugLang` (new) | Search box above the list, preview of PDF, sound and nested archives, translations of the new words |
| 2026-12-26 | `packaging/Lang` | Translations of 7-Zip 26.06; the program name in the texts was replaced |

## Merging a new 7-Zip version

1. `git fetch https://github.com/ip7z/7zip tag <version>` and `git merge <version>`. Resolve conflicts; most of the fork is in its own folder.
2. Unpack the official installer, and run `python3 tools/import_official_files.py <folder>`.
3. Run `python3 tools/mark_modified.py`, and update this file.
