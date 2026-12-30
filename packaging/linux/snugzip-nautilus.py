# The entries of SnugZip in the right-click menu of Nautilus (GNOME Files). It needs python-nautilus
from gi.repository import Gio, GObject, Nautilus

PROGRAM = '@APP@/snugzip'
ARCHIVES = ('.7z', '.zip', '.rar', '.tar', '.gz', '.tgz', '.bz2', '.tbz', '.tbz2', '.xz', '.txz', '.zst', '.tzst',
            '.lzma', '.iso', '.cab', '.arj', '.lzh', '.wim', '.cpio', '.001')


class SnugZipMenu(GObject.GObject, Nautilus.MenuProvider):
    # Nautilus 42 and older give the window as the first argument
    def get_file_items(self, *args):
        files = args[-1]
        paths = [f.get_location().get_path() for f in files]
        if not paths or None in paths:  # no local files, for example in the trash
            return []
        actions = []
        if all(not f.is_directory() and p.lower().endswith(ARCHIVES) for f, p in zip(files, paths)):
            actions.append(('Extract here', '--extract-here'))
            if len(paths) == 1:
                actions.append(('Extract to…', '--extract'))
        actions.append(('Add to archive…', '--add'))

        menu = Nautilus.Menu()
        for label, option in actions:
            item = Nautilus.MenuItem(name='SnugZip::' + option[2:], label=label)
            item.connect('activate', lambda _, o=option: Gio.Subprocess.new([PROGRAM, o, *paths], Gio.SubprocessFlags.NONE))
            menu.append_item(item)
        top = Nautilus.MenuItem(name='SnugZip::menu', label='SnugZip')
        top.set_submenu(menu)
        return [top]
