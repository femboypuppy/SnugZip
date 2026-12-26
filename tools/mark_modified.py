#!/usr/bin/env python3
"""Add a dated notice to the upstream 7-Zip files that this fork has changed (LGPL 2.1, section 2b).

usage: python3 tools/mark_modified.py [--check]
Needs the upstream release tag (git fetch https://github.com/ip7z/7zip tag <version>).
"""
import datetime
import pathlib
import re
import subprocess
import sys

root = pathlib.Path(__file__).resolve().parent.parent
version = re.search(r'MY_VERSION_NUMBERS "([\d.]+)"', (root / 'C/7zVersion.h').read_text())[1]
MARK = 'Modified for SnugZip, '


def git(*args):
    return subprocess.run(['git', *args], cwd=root, check=True, capture_output=True, text=True).stdout.split('\n')


def notice(path):
    text = '%s%s. See MODIFICATIONS.md' % (MARK, datetime.date.today())
    if path.suffix in ('.cpp', '.h', '.rc', '.c'):
        return '// ' + text
    if path.suffix == '.manifest':
        return '<!-- %s -->' % text
    if path.suffix == '.def':
        return '; ' + text
    if path.suffix == '.mak' or path.name == 'makefile':
        return '# ' + text


missing = []
for name in git('diff', '--name-only', '--diff-filter=M', version, '--', 'C', 'CPP', 'Asm', 'DOC'):
    path = root / name
    line = notice(path) if name else None
    if not line:
        continue  # binary files (icons) are listed in MODIFICATIONS.md
    s = path.read_bytes().decode('latin1')  # keeps all bytes
    if MARK in s:
        continue
    missing.append(name)
    if path.suffix == '.manifest':  # nothing can stand before the XML declaration
        pos = s.index('?>') + 2
        s = s[:pos] + line + s[pos:]
    elif s.startswith(('//', ';')):
        pos = s.index('\n') + 1
        s = s[:pos] + line + '\n' + s[pos:]
    else:
        s = line + '\n' + s
    if '--check' not in sys.argv:
        path.write_bytes(s.encode('latin1'))

print('\n'.join(missing))
if '--check' in sys.argv and missing:
    sys.exit('These files have no notice. Run tools/mark_modified.py')
