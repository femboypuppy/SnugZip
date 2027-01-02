#!/bin/sh
# Puts the files of SnugZip into a system folder, for the .deb and the .rpm.
# usage: packaging/linux/system.sh <root folder> <snugz> <snugzip>
set -e
umask 022
src=$(cd "$(dirname "$0")/../.." && pwd)
root=$1
install -Dm755 "$2" "$root/usr/bin/snugz"
install -Dm755 "$3" "$root/usr/bin/snugzip"

# usage: put <file of packaging/linux> <path below the root folder> <mode>
put() {
  mkdir -p "$(dirname "$root/$2")"
  sed 's|@APP@|/usr/bin|' "$src/packaging/linux/$1" > "$root/$2"
  chmod "$3" "$root/$2"
}
put snugzip.desktop usr/share/applications/snugzip.desktop 644
put dolphin-extract.desktop usr/share/kio/servicemenus/snugzip-extract.desktop 755
put dolphin-compress.desktop usr/share/kio/servicemenus/snugzip-compress.desktop 755
put snugzip-nautilus.py usr/share/nautilus-python/extensions/snugzip.py 644
install -Dm644 "$src/assets/logo.png" "$root/usr/share/icons/hicolor/256x256/apps/snugzip.png"
install -Dm644 -t "$root/usr/share/snugzip/Lang" "$src"/packaging/Lang/*
install -Dm644 -t "$root/usr/share/snugzip/SnugLang" "$src"/packaging/SnugLang/*
install -Dm644 -t "$root/usr/share/licenses/snugzip" \
  "$src/LICENSE" "$src/THIRD_PARTY_NOTICES.md" "$src/DOC/copying.txt" "$src/DOC/unRarLicense.txt"
