#!/bin/bash
# temporary: takes the pictures for README.md in CI and prints them into the log
set -euo pipefail
package=$(readlink -f "$1")
tmp=$(mktemp -d)
pids=()
trap 'kill "${pids[@]}" 2>/dev/null || true' EXIT
export HOME="$tmp/home" LANG=C.UTF-8
mkdir -p "$HOME/.config/SnugZip" "$tmp/pkg" "$tmp/demo/Documents" "$tmp/demo/Photos"
unset XDG_DATA_HOME XDG_CONFIG_HOME
tar -xzf "$package" -C "$tmp/pkg"
"$tmp"/pkg/*/install.sh > /dev/null
printf '[updates]\ncheck=false\n' > "$HOME/.config/SnugZip/SnugZip.conf"
cd "$tmp/demo"
convert -size 800x500 'gradient:#f7b267-#f25c54' -fill '#ffe8a3' -draw 'circle 560,210 560,270' \
  -fill '#5b3b73' -draw 'polygon 0,500 0,380 210,230 430,500' -fill '#3a2a5e' -draw 'polygon 170,500 470,270 800,470 800,500' Photos/evening.png
convert -size 600x400 'gradient:#8ecae6-#219ebc' Photos/sea.png
for i in $(seq 40); do echo "Line $i of the notes for the trip."; done > Documents/notes.txt
printf 'bread\nmilk\ncoffee\n' > Documents/shopping.txt
echo 'Holiday photos and notes.' > readme.txt
"$HOME/.local/bin/snugz" a -bso0 -bsp0 ../holiday.7z .
Xvfb -displayfd 3 -screen 0 1280x900x24 3> "$tmp/display" 2>/dev/null & pids+=($!)
for _ in $(seq 50); do [ -s "$tmp/display" ] && break; sleep .1; done
DISPLAY=":$(cat "$tmp/display")"; export DISPLAY
openbox > /dev/null 2>&1 & pids+=($!)
sleep 1
export QT_QPA_PLATFORMTHEME=kde XDG_CURRENT_DESKTOP=KDE KDE_SESSION_VERSION=6
for theme in light dark; do
  if [ $theme = dark ]; then scheme=BreezeDark icons=breeze-dark; else scheme=BreezeLight icons=breeze; fi
  if [ -e /usr/share/color-schemes/$scheme.colors ]; then
    { cat /usr/share/color-schemes/$scheme.colors; printf '\n[Icons]\nTheme=%s\n' $icons; } > "$HOME/.config/kdeglobals"
  fi
  "$HOME/.local/bin/snugzip" "$tmp/holiday.7z" > "$tmp/log" 2>&1 & program=$!; pids+=($program)
  window=
  for _ in $(seq 60); do
    window=$(xdotool search --onlyvisible --name 'holiday.7z - SnugZip$' 2>/dev/null | tail -1) || true
    [ -n "$window" ] && break
    sleep .5
  done
  xdotool windowsize "$window" 1000 600; sleep 1
  xdotool windowactivate --sync "$window"; sleep 1
  xdotool type Photos; sleep 1
  xdotool key Right; sleep .5; xdotool key Down; sleep 2
  import -window "$window" "$tmp/linux-$theme.png"
  kill $program; wait $program 2>/dev/null || true
  # fewer colors make the picture much smaller
  convert "$tmp/linux-$theme.png" -strip -colors 256 "PNG8:$tmp/linux-$theme.png"
  echo "PICTURE linux-$theme.png $(base64 -w0 "$tmp/linux-$theme.png")"
done
