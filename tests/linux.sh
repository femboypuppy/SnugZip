#!/bin/bash
# Tests of the Linux package. usage: tests/linux.sh dist/release/SnugZip-<version>-linux-<arch>.tar.gz [picture.png]
# The window is tested if the package has it. This needs wine, xvfb, xdotool and imagemagick.
set -euo pipefail
package=$(realpath "$1")
picture=$(realpath -m "${2:-/dev/null}")
tmp=$(mktemp -d)
pids=()
finish() {
  [ -d "$tmp/home/.local/share/snugzip-wine" ] && WINEPREFIX="$tmp/home/.local/share/snugzip-wine" wineserver -k 2>/dev/null
  [ ${#pids[@]} = 0 ] || kill "${pids[@]}" 2>/dev/null
  rm -rf "$tmp"
}
trap finish EXIT
fail() { echo "FAILED: $*" >&2; exit 1; }

export HOME="$tmp/home" LANG=C.UTF-8
unset XDG_DATA_HOME
mkdir -p "$HOME" "$tmp/package" "$tmp/src/sub"
tar -xzf "$package" -C "$tmp/package"
"$tmp"/package/*/install.sh
z="$HOME/.local/bin/snugz"

head -c 3000000 /dev/urandom > "$tmp/src/random.bin"
printf 'SnugZip %.0s\n' $(seq 50000) > "$tmp/src/sub/text é 猫 #1.txt"
cp "$(readlink -f "$z")" "$tmp/src/sub/program"  # for the filters
cd "$tmp/src"
for type in 7z zip tar wim; do
  "$z" a -bso0 -bsp0 "-t$type" "../a.$type" .
  "$z" x -bso0 -bsp0 "-o../out-$type" "../a.$type"
  diff -r . "../out-$type" || fail "$type"
  echo "ok $type"
done
for type in gzip bzip2 xz; do
  "$z" a -bso0 -bsp0 "-t$type" "../a.$type" random.bin
  "$z" e -so -bsp0 "../a.$type" | cmp - random.bin || fail "$type"
  echo "ok $type"
done
"$z" a -bso0 -bsp0 -psecret -mhe=on ../enc.7z .
"$z" t -bso0 -bsp0 -psecret ../enc.7z
if "$z" t -bso0 -bse0 -bsp0 -pwrong ../enc.7z; then fail 'wrong password'; fi
echo 'ok encryption'

if [ -d "$HOME/.local/share/snugzip/windows" ]; then
  # it stands for the Linux program that opens a file
  mkdir "$tmp/bin"
  printf '#!/bin/sh\necho "$1" >> "%s"\n' "$tmp/opened" > "$tmp/bin/xdg-open"
  chmod +x "$tmp/bin/xdg-open"
  export PATH="$tmp/bin:$PATH"
  (cd sub && "$z" a -bso0 -bsp0 '../../one file.7z' text*)

  Xvfb -displayfd 3 -screen 0 1280x900x24 3> "$tmp/display" 2>/dev/null & pids+=($!)
  for _ in $(seq 50); do [ -s "$tmp/display" ] && break; sleep .1; done
  DISPLAY=":$(cat "$tmp/display")"; export DISPLAY
  # as if the user chose the dark theme
  mkdir -p "$HOME/.local/share/snugzip-wine"
  export WINEPREFIX="$HOME/.local/share/snugzip-wine"
  WINEARCH=win64 WINEDEBUG=-all WINEDLLOVERRIDES='mscoree,mshtml,winemenubuilder.exe=' \
    wine reg add 'HKCU\Software\SnugZip\FM' /v Theme /t REG_DWORD /d 2 /f > /dev/null
  # The second start is in a new Wine session, like after a restart of the computer
  for start in first second; do
    "$HOME/.local/bin/snugzip" "$tmp/one file.7z" > "$tmp/log" 2>&1 & app=$!
    for _ in $(seq 120); do window=$(xdotool search --name 'one file.7z' 2>/dev/null | tail -1) && [ -n "$window" ] && break; sleep .5; done
    [ -n "$window" ] || { cat "$tmp/log"; fail "no window at the $start start"; }
    sleep 2
    import -window "$window" "$tmp/dark.png"
    [ "$picture" = /dev/null ] || cp "$tmp/dark.png" "$picture"
    light=$(convert "$tmp/dark.png" -colorspace Gray -threshold 60% -format '%[fx:int(mean*1000)]' info:)
    colors=$(identify -format %k "$tmp/dark.png")
    # the text is about 1% of the window, and white column titles are 2% more
    [ "$light" -lt 20 ] && [ "$colors" -gt 50 ] || fail "dark window at the $start start: $light/1000 light, $colors colors"
    echo "ok dark window at the $start start: $light/1000 light, $colors colors"
    if [ $start = first ]; then
      xdotool key --window "$window" alt+F4
      wait $app
      wineserver -w || true
    fi
  done

  # the first row
  xdotool mousemove --window "$window" 45 115 click --repeat 2 --delay 80 1
  sleep 4
  [ "$(wc -l < "$tmp/opened")" = 1 ] && grep -q '/text%20%C3%A9%20%E7%8C%AB%20%231.txt$' "$tmp/opened" ||
    fail "opened: $(cat "$tmp/opened")"
  echo 'ok a file from an archive opens in a Linux program, once'
  wineserver -k || true
fi

cd "$tmp"
"$HOME/.local/share/snugzip/install.sh" --uninstall
left=$(find "$HOME/.local" ! -type d)
[ -z "$left" ] || fail "left after uninstall: $left"
echo 'ok uninstall'
