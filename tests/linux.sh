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
  # "Noto Sans" as the font of the desktop: its full name is "Noto Sans Regular", which Wine needs for the check below
  mkdir -p "$HOME/.config/fontconfig"
  echo '<fontconfig><alias binding="same"><family>sans-serif</family><prefer><family>Noto Sans</family></prefer></alias></fontconfig>' \
    > "$HOME/.config/fontconfig/fonts.conf"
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
      # the newer Wine of Arch can destroy a window while the test works with it: then it is searched again
      for _ in $(seq 10); do
        xdotool key --window "$window" alt+F4 || echo "window $window is gone, searching again"
        for _ in $(seq 10); do kill -0 $app 2>/dev/null || break 2; sleep .5; done
        window=$(xdotool search --name 'one file.7z' 2>/dev/null | tail -1) || true
      done
      ! kill -0 $app 2>/dev/null || fail 'the window does not close'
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
  wineserver -w || true

  # without a font for them, the letters are boxes, and then both rows look the same
  echo x > '猫猫猫猫.txt'; echo x > '犬犬犬犬.txt'
  "$z" a -bso0 -bsp0 cjk.7z '猫猫猫猫.txt' '犬犬犬犬.txt'
  "$HOME/.local/bin/snugzip" "$tmp/src/cjk.7z" > "$tmp/log" 2>&1 &
  window=
  for _ in $(seq 120); do window=$(xdotool search --name 'cjk.7z' 2>/dev/null | tail -1) && [ -n "$window" ] && break; sleep .5; done
  [ -n "$window" ] || { cat "$tmp/log"; fail 'no window for the archive with CJK names'; }
  sleep 2
  import -window "$window" "$tmp/cjk.png"
  for row in 113 131; do convert "$tmp/cjk.png" -crop "40x11+22+$row" +repage "$tmp/row$row.png"; done
  differ=$(compare -metric AE "$tmp/row113.png" "$tmp/row131.png" null: 2>&1 || true)
  # newer ImageMagick prints a decimal number, so awk compares it
  awk -v d="${differ%% *}" 'BEGIN { exit !(d + 0 > 20) }' || fail "CJK names are boxes: the rows differ in $differ pixels"
  echo "ok CJK names have their letters: the rows differ in $differ pixels"
  wineserver -k || true
fi

cd "$tmp"
"$HOME/.local/share/snugzip/install.sh" --uninstall
# mimeinfo.cache and intent.cache belong to the desktop: they stay, but without SnugZip
left=$(find "$HOME/.local" ! -type d ! -name mimeinfo.cache ! -name intent.cache)
if [ -d "$HOME/.local/share/applications" ] && grep -rqi snugzip "$HOME/.local/share/applications"; then
  fail 'a desktop index still names SnugZip'
fi
[ -z "$left" ] || fail "left after uninstall: $left"
echo 'ok uninstall'
