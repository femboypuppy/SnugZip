#!/bin/sh
# Installs SnugZip for the current user, without root. usage: ./install.sh [--uninstall]
set -e
data="${XDG_DATA_HOME:-$HOME/.local/share}"
app="$data/snugzip"
bin="$HOME/.local/bin"

remove() {
  rm -rf "$app"
  rm -f "$data/applications/snugzip.desktop" "$data/icons/hicolor/256x256/apps/snugzip.png"
  rm -f "$data/kio/servicemenus/snugzip-extract.desktop" "$data/kio/servicemenus/snugzip-compress.desktop"
  # Python can leave a compiled copy next to it
  rm -f "$data/nautilus-python/extensions/snugzip.py" "$data/nautilus-python/extensions/__pycache__"/snugzip.*
  for name in snugzip snugz; do
    if [ "$(readlink "$bin/$name")" = "$app/$name" ]; then rm "$bin/$name"; fi
  done
}

if [ "$1" = --uninstall ]; then
  remove
  # settings, and the folder of Wine that the window of SnugZip 1.1 used
  rm -rf "${XDG_CONFIG_HOME:-$HOME/.config}/SnugZip" "$data/snugzip-wine"
  # the list of programs that open each file type must not name SnugZip any more
  update-desktop-database "$data/applications" 2>/dev/null || true
  echo 'SnugZip and its settings are removed.'
  exit
fi

cd "$(dirname "$(readlink -f "$0")")"
if [ "$PWD" = "$(readlink -f "$app")" ]; then echo 'SnugZip is installed already.'; exit; fi
for name in snugzip snugz; do
  if [ -e "$bin/$name" ] && [ "$(readlink "$bin/$name")" != "$app/$name" ]; then
    echo "$bin/$name belongs to another program. Nothing was changed." >&2; exit 1
  fi
done
remove
mkdir -p "$app" "$bin"
cp -R . "$app"
ln -s "$app/snugz" "$bin/snugz"
ln -s "$app/snugzip" "$bin/snugzip"
mkdir -p "$data/applications" "$data/icons/hicolor/256x256/apps"
cp snugzip.png "$data/icons/hicolor/256x256/apps"
sed "s|@APP@|$app|" snugzip.desktop > "$data/applications/snugzip.desktop"
# the right-click menus of Dolphin and Nautilus
mkdir -p "$data/kio/servicemenus" "$data/nautilus-python/extensions"
for name in extract compress; do
  sed "s|@APP@|$app|" "dolphin-$name.desktop" > "$data/kio/servicemenus/snugzip-$name.desktop"
  chmod +x "$data/kio/servicemenus/snugzip-$name.desktop" # KDE does not run it without this
done
sed "s|@APP@|$app|" snugzip-nautilus.py > "$data/nautilus-python/extensions/snugzip.py"
update-desktop-database "$data/applications" 2>/dev/null || true
if ldd "$app/snugzip" 2>&1 | grep -q 'not found'; then
  echo 'The SnugZip window needs Qt 6. Install "qt6-base" (Arch) or "libqt6widgets6" and "libqt6network6" (Debian, Ubuntu).'
fi
if [ -d "$data/snugzip-wine" ]; then
  echo "The window does not use Wine any more. You can delete the folder $data/snugzip-wine"
fi
echo "SnugZip is installed in $app"
case ":$PATH:" in
  *":$bin:"*) ;;
  *) echo "Add $bin to PATH to use the commands snugzip and snugz." ;;
esac
