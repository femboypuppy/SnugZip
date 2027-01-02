# Third-party notices

SnugZip contains or uses the work below. The full license texts are in [LICENSE](LICENSE),
[DOC/copying.txt](DOC/copying.txt) and [DOC/unRarLicense.txt](DOC/unRarLicense.txt).

| Component | Where | Copyright | License |
|---|---|---|---|
| 7-Zip 26.06 | `C`, `CPP`, `Asm`, `DOC` | 1999-2026 Igor Pavlov | GNU LGPL 2.1 or later; some files are public domain, as stated in them |
| unRAR decoder code | `CPP/7zip/Compress/Rar*` | Alexander Roshal, Igor Pavlov | GNU LGPL **with the unRAR restriction** |
| LZFSE decoder | `CPP/7zip/Compress/LzfseDecoder.cpp` | 2015-2016 Apple Inc.; Igor Pavlov | BSD 3-clause |
| Zstandard decoder | `C/ZstdDec.c` | Facebook, Inc.; 2023-2026 Igor Pavlov | BSD 3-clause |
| XXH64 | `C/Xxh64.c` | 2012-2021 Yann Collet; 2023-2026 Igor Pavlov | BSD 2-clause |
| Translations | `packaging/Lang` | The translators, named in each file | GNU LGPL, from the official 7-Zip 26.06 release |
| Help file | `packaging/7-zip.chm` | Igor Pavlov | GNU LGPL, from the official 7-Zip 26.06 release, not changed |
| Qt 6 | used by the Linux window; from your system, not in the packages | The Qt Company Ltd. and others | GNU LGPL 3 |
| Poppler 25.03.0 (`pdftoppm`) | only in the Flatpak package, built from [its source](https://poppler.freedesktop.org/poppler-25.03.0.tar.xz); a program of its own, which SnugZip starts | The Poppler developers and Glyph & Cog | GNU GPL 2 or 3 |
| Inno Setup | makes the installer, not in this repository | Jordan Russell, Martijn Laan | [Inno Setup License](https://jrsoftware.org/files/is/license.txt) |

## unRAR restriction

The code in `CPP/7zip/Compress/Rar*` may not be used to develop a RAR (WinRAR) compatible archiver, and
may not be used to re-create the RAR compression algorithm, which is proprietary. SnugZip only unpacks RAR archives.

## Names

7-Zip is the program of Igor Pavlov. SnugZip is an independent fork and has no connection with Igor Pavlov, 7-zip.org or RARLAB.
The names of other programs and formats are used only to describe compatibility.
