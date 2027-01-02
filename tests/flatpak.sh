#!/bin/bash
# Installs the Flatpak package and tries it. usage: dbus-run-session -- xvfb-run -a tests/flatpak.sh <file.flatpak>
set -euo pipefail
id=io.github.femboypuppy.SnugZip
flatpak install --user -y "$1"
# in the home folder: the package does not see /tmp
tmp=$(mktemp -d "$HOME/snugzip-test.XXXXXX")
trap 'flatpak kill $id 2> /dev/null || true; rm -r "$tmp"' EXIT

echo hello > "$tmp/a.txt"
flatpak run --command=snugz $id a "$tmp/a.7z" "$tmp/a.txt" > /dev/null
flatpak run --command=snugz $id x "$tmp/a.7z" -o"$tmp/out" > /dev/null
cmp "$tmp/a.txt" "$tmp/out/a.txt"
echo "ok pack and unpack"

# the programs that the preview uses: PDF, then sound
flatpak run --command=pdftoppm $id -v
flatpak run --command=sh $id -c 'for tool in ffplay pw-play paplay; do command -v $tool || true; done' > "$tmp/players"
cat "$tmp/players"
test -s "$tmp/players"
echo "ok programs for the preview"

flatpak run $id "$tmp/a.7z" &
timeout 60 xdotool search --sync --name 'a\.7z' > /dev/null
echo "ok the window opens an archive"
