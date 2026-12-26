#!/usr/bin/env python3
"""Copy the translations and the help file from an official 7-Zip release.

They are not in the upstream source repository, only in the release installers.
usage: 7z x 7zXXXX-x64.exe -o<dir>; python3 tools/import_official_files.py <dir>
"""
import pathlib
import re
import shutil
import sys

SIGNATURE = '7-Zip'  # LangUtils.cpp accepts only files with this line after ID 0

NAME = re.compile(r'(?<![./\\\w])7-zip(?!\.(org|chm|dll))', re.I)

src = pathlib.Path(sys.argv[1])
root = pathlib.Path(__file__).resolve().parent.parent
out = root / 'packaging' / 'Lang'
out.mkdir(parents=True, exist_ok=True)

files = sorted((src / 'Lang').glob('*.t?t'))
assert files, 'no language files'
for f in files:
    lines = f.read_text('utf-8-sig').replace('\r\n', '\n').split('\n')
    pos = lines.index('0') + 1
    assert lines[pos] == SIGNATURE, f
    # comments (translator credits) stay unchanged
    lines = [s if i == pos or s.startswith(';') else NAME.sub('SnugZip', s)
             for i, s in enumerate(lines)]
    (out / f.name).write_text('\n'.join(lines), 'utf-8-sig', newline='\n')
shutil.copy(src / '7-zip.chm', root / 'packaging' / '7-zip.chm')
print(len(files), 'language files')
