#!/bin/sh
# Installs SnugZip for the current user, without root. usage: ./install.sh [--uninstall]
set -e
data="${XDG_DATA_HOME:-$HOME/.local/share}"
app="$data/snugzip"
bin="$HOME/.local/bin"

remove() {
  rm -rf "$app"
  rm -f "$data/applications/snugzip.desktop" "$data/icons/hicolor/256x256/apps/snugzip.png"
  for name in snugzip snugz; do
    if [ "$(readlink "$bin/$name")" = "$app/$name" ]; then rm "$bin/$name"; fi
  done
}

if [ "$1" = --uninstall ]; then
  remove
  rm -rf "$data/snugzip-wine"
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
if [ -d windows ]; then
  mkdir -p "$data/applications" "$data/icons/hicolor/256x256/apps"
  ln -s "$app/snugzip" "$bin/snugzip"
  cp snugzip.png "$data/icons/hicolor/256x256/apps"
  sed "s|@APP@|$app|" snugzip.desktop > "$data/applications/snugzip.desktop"
  update-desktop-database "$data/applications" 2>/dev/null || true
  command -v wine >/dev/null || command -v wine64 >/dev/null ||
    echo 'The SnugZip window needs Wine. Install the package "wine" with the package manager of your system.'
fi
echo "SnugZip is installed in $app"
case ":$PATH:" in
  *":$bin:"*) ;;
  *) echo "Add $bin to PATH to use the commands snugzip and snugz." ;;
esac
