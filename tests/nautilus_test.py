#!/usr/bin/python3
# Test of packaging/linux/snugzip-nautilus.py with the real Nautilus bindings (python3-nautilus)
import pathlib
import tempfile
import time

# the version that is installed, as the menu takes it too: Nautilus has asked for its own before it loads the menu
from gi.repository import Gio

tmp = pathlib.Path(tempfile.mkdtemp())
# it stands for SnugZip, and writes down how it was started
program = tmp / 'snugzip'
program.write_text(f'#!/bin/sh\nprintf "%s|" "$@" > "{tmp}/started"\n')
program.chmod(0o755)
source = pathlib.Path(__file__).resolve().parent.parent / 'packaging/linux/snugzip-nautilus.py'
module = {}
exec(source.read_text().replace('@APP@', str(tmp)), module)


class File:
    def __init__(self, path, folder=False):
        self.path, self.folder = path, folder

    def get_location(self):
        return Gio.File.new_for_uri('trash:///x') if self.path is None else Gio.File.new_for_path(self.path)

    def is_directory(self):
        return self.folder


def menu(*files):
    top = module['SnugZipMenu']().get_file_items(list(files))
    if not top:
        return {}
    assert top[0].props.label == 'SnugZip'
    return {item.props.label: item for item in top[0].props.menu.get_items()}


assert list(menu(File('/a/b.7z'))) == ['Extract here', 'Extract to…', 'Add to archive…']
assert list(menu(File('/a/b.TAR.GZ'), File('/a/c.zip'))) == ['Extract here', 'Add to archive…']
assert list(menu(File('/a/b.7z'), File('/a/notes.txt'))) == ['Add to archive…']
assert list(menu(File('/a/folder.zip', folder=True))) == ['Add to archive…']
assert menu(File(None)) == {} and menu() == {}

menu(File('/a/é 1.7z'), File('/a/2.zip'))['Extract here'].activate()
started = tmp / 'started'
for _ in range(50):
    if started.exists() and started.read_text():
        break
    time.sleep(0.1)
assert started.read_text() == '--extract-here|/a/é 1.7z|/a/2.zip|', started.read_text()
print('ok nautilus menu')
