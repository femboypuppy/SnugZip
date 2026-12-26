# Contributing

Thank you for helping! Bug reports, translations, icons and code are all welcome.

- **Is it a SnugZip problem?** SnugZip changes the look, the settings, the context menu and the installer. Problems with
  archive formats or compression usually come from 7-Zip. Please check if the official 7-Zip has them too.
- **Keep the difference to 7-Zip small.** Put new code in `CPP/7zip/UI/SnugZip`, and change original files only where they call it.
  Don't reformat original code. This keeps merges of new 7-Zip versions easy.
- Changed an original file for the first time? Run `python3 tools/mark_modified.py` to add the dated notice that the LGPL requires,
  and add a line to [MODIFICATIONS.md](MODIFICATIONS.md).
- No new libraries or frameworks. SnugZip is plain C++ and Win32.
- Never share names, registry keys or CLSIDs with 7-Zip.
- Use only artwork that you made, or that has a compatible license.
- Check your change in the light and the dark theme, and run the [tests](BUILD.md#tests).

Your contribution is licensed under the GNU LGPL 2.1 or later. You can't use the code in `CPP/7zip/Compress/Rar*` to make a RAR archiver.
