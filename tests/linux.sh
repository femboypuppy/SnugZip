#!/bin/bash
# Tests of the Linux package. usage: tests/linux.sh dist/release/SnugZip-<version>-linux-<arch>.tar.gz [picture.png]
# This needs Qt 6, xvfb, openbox, xdotool, imagemagick and pdftoppm (poppler). With SNUGZIP_TEST_PLASMA=1 it also needs
# plasma-integration and breeze, and checks that the window has the dark theme of KDE Plasma.
set -euo pipefail
package=$(realpath "$1")
picture=$(realpath -m "${2:-/dev/null}")
tmp=$(mktemp -d)
pids=()
finish() {
  [ ${#pids[@]} = 0 ] || kill "${pids[@]}" 2>/dev/null || true
  rm -rf "$tmp"
}
trap finish EXIT
fail() { echo "FAILED: $*" >&2; exit 1; }

export HOME="$tmp/home" LANG=C.UTF-8
unset XDG_DATA_HOME XDG_CONFIG_HOME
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

app="$HOME/.local/share/snugzip/snugzip"
if ldd "$app" | grep 'not found'; then fail 'a library is missing'; fi
# it stands for the Linux program that opens a file
mkdir "$tmp/bin"
printf '#!/bin/sh\necho "$1" >> "%s"\n' "$tmp/opened" > "$tmp/bin/xdg-open"
chmod +x "$tmp/bin/xdg-open"
export PATH="$tmp/bin:$PATH"
if [ -n "${SNUGZIP_TEST_PLASMA:-}" ]; then
  # as on KDE Plasma with the dark theme
  export QT_QPA_PLATFORMTHEME=kde XDG_CURRENT_DESKTOP=KDE KDE_SESSION_VERSION=6
  mkdir -p "$HOME/.config"
  { cat /usr/share/color-schemes/BreezeDark.colors; printf '\n[Icons]\nTheme=breeze-dark\n'; } > "$HOME/.config/kdeglobals"
fi

# the right-click menus of Dolphin and Nautilus
data="$HOME/.local/share"
for name in extract compress; do
  menu="$data/kio/servicemenus/snugzip-$name.desktop"
  [ -x "$menu" ] && grep -q "^Exec=\"$data/snugzip/snugzip\" --" "$menu" || fail "no menu of Dolphin: $name"
done
grep -q "^PROGRAM = '$data/snugzip/snugzip'$" "$data/nautilus-python/extensions/snugzip.py" || fail 'no menu of Nautilus'
echo 'ok the menus of the file managers are installed'

# it stands for GitHub, which forwards "releases/latest" to the newest version
cat > "$tmp/server.py" <<'END'
import http.server, sys
class Handler(http.server.BaseHTTPRequestHandler):
    def do_HEAD(self):
        self.send_response(302)
        self.send_header('Location', 'https://github.com/femboypuppy/SnugZip/releases/tag/v99.0.0')
        self.end_headers()
server = http.server.HTTPServer(('127.0.0.1', 0), Handler)
open(sys.argv[1], 'w').write(str(server.server_port))
server.serve_forever()
END
python3 "$tmp/server.py" "$tmp/port" 2>/dev/null & pids+=($!)
for _ in $(seq 50); do [ -s "$tmp/port" ] && break; sleep .1; done
export SNUGZIP_UPDATE_URL="http://127.0.0.1:$(cat "$tmp/port")/" no_proxy=127.0.0.1

Xvfb -displayfd 3 -screen 0 1280x900x24 3> "$tmp/display" 2>/dev/null & pids+=($!)
for _ in $(seq 300); do [ -s "$tmp/display" ] && break; sleep .1; done  # a busy runner takes more than 5 seconds
DISPLAY=":$(cat "$tmp/display")"; export DISPLAY
openbox > /dev/null 2>&1 & pids+=($!)
sleep 1

# waits for the window with this title, and gives it the keyboard
focus() {
  window=
  for _ in $(seq 60); do
    window=$(xdotool search --onlyvisible --name "$1" 2>/dev/null | tail -1) || true
    [ -n "$window" ] && break
    sleep .5
  done
  [ -n "$window" ] || { cat "$tmp/log"; import -window root "$picture" || true; fail "no window $1"; }
  sleep .5
  xdotool windowactivate --sync "$window"
  sleep .5
}
start() { "$HOME/.local/bin/snugzip" "$@" > "$tmp/log" 2>&1 & program=$!; pids+=($program); }
press() { xdotool key "$@"; sleep 1; }
until_true() { for _ in $(seq 40); do if "$@" > /dev/null 2>&1; then return; fi; sleep .5; done; return 1; }
stop() { kill "$program"; wait "$program" 2>/dev/null || true; }

# a newer version is shown, and its button opens the download page
start
focus '^SnugZip$'
sleep 2
press alt+d
until_true grep -qx 'https://github.com/femboypuppy/SnugZip/releases/latest' "$tmp/opened" ||
  fail "no notice about a new version: $(cat "$tmp/opened" 2>/dev/null)"
echo 'ok notice about a new version'
stop
rm "$tmp/opened"
# the other tests are without the notice
mkdir -p "$HOME/.config/SnugZip"
printf '[updates]\ncheck=false\n' > "$HOME/.config/SnugZip/SnugZip.conf"

(cd sub && "$z" a -bso0 -bsp0 '../../one file.7z' text*)
start "$tmp/one file.7z"
focus ' - SnugZip$'
import -window "$window" "$tmp/window.png"
[ "$picture" = /dev/null ] || cp "$tmp/window.png" "$picture"
light=$(convert "$tmp/window.png" -colorspace Gray -threshold 60% -format '%[fx:int(mean*1000)]' info:)
if [ -n "${SNUGZIP_TEST_PLASMA:-}" ]; then
  [ "$light" -lt 100 ] || fail "the window is not dark: $light/1000 light"
  echo "ok the window has the dark theme of Plasma: $light/1000 light"
fi

# the first row
press Return
until_true test -s "$tmp/opened" || fail 'nothing opened'
[ "$(wc -l < "$tmp/opened")" = 1 ] && grep -q '/text%20%C3%A9%20%E7%8C%AB%20%231.txt$' "$tmp/opened" ||
  fail "opened: $(cat "$tmp/opened")"
echo 'ok a file from an archive opens in a Linux program, once'

# the other program saves the file, and the user comes back
url=$(sed 's|^file://||' "$tmp/opened")
echo changed > "$(printf '%b' "${url//%/\\x}")"
xdotool windowminimize "$window"; sleep 1
xdotool windowactivate --sync "$window"
focus '^SnugZip$'
press Return
saved() { [ "$("$z" e -so -bsp0 "$tmp/one file.7z")" = changed ]; }
until_true saved || fail 'the changed file is not in the archive'
echo 'ok a changed file goes back into the archive'

focus ' - SnugZip$'
press ctrl+e
focus '^Extract$'
press Return
until_true grep -q changed "$tmp/one file/text é 猫 #1.txt" || fail 'not extracted'
echo 'ok extract'
focus ' - SnugZip$'
press ctrl+e
focus '^Extract$'
press Return
focus '^SnugZip$' # the question about files that are there already
press Escape
focus ' - SnugZip$'
press ctrl+q
until_true sh -c "! kill -0 $program" || fail 'the window does not close'
echo 'ok a question before files are replaced, and the window closes'

# the tree and the sidebar
mkdir -p "$tmp/media/sub"
echo inside > "$tmp/media/sub/inner.txt"
echo 'a line of text' > "$tmp/media/note.txt"
convert -size 400x300 'xc:#ff0000' "$tmp/media/red.png"
printf '%%PDF-1.4\n1 0 obj<</Type/Catalog/Pages 2 0 R>>endobj\n2 0 obj<</Type/Pages/Kids[3 0 R]/Count 1>>endobj\n3 0 obj<</Type/Page/Parent 2 0 R/MediaBox[0 0 200 200]/Contents 4 0 R>>endobj\n4 0 obj<</Length 30>>stream\n0 0 1 rg 0 0 200 200 re f\nendstream endobj\ntrailer<</Root 1 0 R>>\n%%%%EOF\n' > "$tmp/media/blue.pdf"
echo 'not really a sound' > "$tmp/media/song.wav"
(cd "$tmp/media" && "$z" a -bso0 -bsp0 ../media.7z .)
# it stands for the player
printf '#!/bin/sh\necho "$*" >> "%s"\n' "$tmp/played" > "$tmp/bin/ffplay"
chmod +x "$tmp/bin/ffplay"
# typing the start of a name selects it
pick() { sleep 1; xdotool type "$1"; sleep 2; }
# how many pixels of the window have exactly this color
pixels() {
  import -window "$window" "$tmp/shot.png"
  convert "$tmp/shot.png" -fill black +opaque "$1" -fill white -opaque "$1" -format '%[fx:int(mean*w*h)]' info:
}

start "$tmp/media.7z"
focus 'media.7z - SnugZip$'
pick red
red=$(pixels '#ff0000')
[ "$red" -gt 10000 ] || fail "no preview of a picture: $red red pixels"
echo "ok preview of a picture: $red red pixels"
[ "$picture" = /dev/null ] || cp "$tmp/shot.png" "${picture%.png}-preview.png"
pick blue
blue=$(pixels '#0000ff')
[ "$blue" -gt 10000 ] || fail "no preview of a PDF: $blue blue pixels"
echo "ok preview of a PDF: $blue blue pixels"
pick song
press alt+p
until_true grep -q -- '-protocol_whitelist file .*\.wav$' "$tmp/played" || fail 'the sound does not play'
echo 'ok sound'

pick sub
press Return # opens the folder
press Down
press ctrl+e
focus '^Extract$'
press Return
until_true test -f "$tmp/media/inner.txt" || fail 'the selected file is not extracted'
[ ! -e "$tmp/media/media" ] || fail 'more than the selected file is extracted'
echo 'ok only the selected file of a folder'
focus 'media.7z - SnugZip$'
press Return
until_true grep -q '/sub/inner.txt$' "$tmp/opened" || fail "not opened: $(cat "$tmp/opened")"
echo 'ok a file in a folder of the tree'
press Delete
focus '^SnugZip$'
press Return
gone() { ! "$z" l -ba "$tmp/media.7z" | grep -q inner.txt; }
until_true gone || fail 'not deleted'
echo 'ok delete'
stop

# the sidebar asks for the password only when the user wants it
"$z" a -bso0 -bsp0 -psecret "$tmp/locked.zip" "$tmp/media/red.png"
start "$tmp/locked.zip"
focus 'locked.zip - SnugZip$'
pick red
press alt+s
focus '^Password$'
xdotool type secret
press Return
focus 'locked.zip - SnugZip$'
sleep 2
red=$(pixels '#ff0000')
[ "$red" -gt 10000 ] || fail "no preview of a protected picture: $red red pixels"
echo 'ok preview of a protected file'
stop

# a program that is named like a document, and an archive that unpacks to far more than its size
mkdir -p "$tmp/bad/in" "$tmp/big/in"
echo 'echo no' > "$tmp/bad/in/photo.jpg.sh"
truncate -s 1100M "$tmp/big/in/zeros"
(cd "$tmp/bad/in" && "$z" a -bso0 -bsp0 ../a.7z .)
(cd "$tmp/big/in" && "$z" a -bso0 -bsp0 -mx1 ../a.7z .)
for case in bad big; do
  rm -r "$tmp/$case/in"
  start "$tmp/$case/a.7z"
  focus 'a.7z - SnugZip$'
  press ctrl+e
  focus '^Extract$'
  press Return
  focus '^SnugZip$' # the warning. Enter means "No"
  press Return
  sleep 1
  [ -z "$(find "$tmp/$case" -type f ! -name a.7z)" ] || fail "extracted without a yes: $case"
  stop
done
echo 'ok a warning before a disguised program or a huge archive is extracted'

tar -czf "$tmp/packed.tar.gz" -C "$tmp/src" sub
start "$tmp/packed.tar.gz"
focus 'packed.tar.gz - SnugZip$'
press ctrl+e
focus '^Extract$'
press Return
until_true diff -r "$tmp/src/sub" "$tmp/packed/sub" || fail 'tar.gz'
echo 'ok the files of a tar.gz'
stop

start "$tmp/src/sub"
focus '^New archive$'
press Return
until_true "$z" t "$tmp/src/sub.7z" || fail 'no new archive'
[ "$("$z" l -ba "$tmp/src/sub.7z" | grep -c 'text é')" = 1 ] || fail 'the new archive has not the files'
echo 'ok a new archive'
stop

# "Extract here" of the menu: a folder for several items, none for one item, and nothing is replaced
mkdir -p "$tmp/here/in/sub"
echo one > "$tmp/here/in/a.txt"
echo two > "$tmp/here/in/sub/b.txt"
(cd "$tmp/here/in" && "$z" a -bso0 -bsp0 ../several.7z . && "$z" a -bso0 -bsp0 -ttar ../single.tar sub && "$z" a -bso0 -bsp0 -tgzip ../single.tar.gz ../single.tar)
rm -r "$tmp/here/in"
"$HOME/.local/bin/snugzip" --extract-here "$tmp/here/several.7z" "$tmp/here/single.tar.gz"
"$HOME/.local/bin/snugzip" --extract-here "$tmp/here/several.7z"
made=$(cd "$tmp/here" && find . -type f ! -name '*.7z' ! -name '*.tar' ! -name '*.gz' | LC_ALL=C sort | tr '\n' ' ')
[ "$made" = './several (1)/a.txt ./several (1)/sub/b.txt ./several/a.txt ./several/sub/b.txt ./sub/b.txt ' ] || fail "extract here: $made"
[ -z "$(find "$tmp/here" -name '.snugzip-*')" ] || fail 'a temporary folder is left'
echo 'ok extract here'

# "Add to archive" of the menu, and a tar.gz. Alt+F is "Format", and the box finds the typed text
start --add "$tmp/src/sub"
focus '^New archive$'
press alt+f
xdotool type tar.gz; sleep 1
press Return
focus 'sub.tar.gz - SnugZip$'
"$z" e -so -bsp0 "$tmp/src/sub.tar.gz" | "$z" l -si -ttar -ba | grep -q 'text é' || fail 'the tar.gz has not the files'
[ -z "$(find "$tmp/src" -name '.snugzip-*' -o -name '*.part')" ] || fail 'a temporary file is left'
echo 'ok a new tar.gz'
stop

# the last archive is the first one in "Open recent"
start
focus '^SnugZip$'
press alt+f
press r
press Return
focus 'sub.tar.gz - SnugZip$'
echo 'ok recent archives'
stop

# the search hides the other files, also from the selection: Ctrl+A and Ctrl+E take only what is found
mkdir -p "$tmp/find/in/deep"
echo a > "$tmp/find/in/other.txt"
echo b > "$tmp/find/in/deep/needle.txt"
(cd "$tmp/find/in" && "$z" a -bso0 -bsp0 ../find.7z .)
start "$tmp/find/find.7z"
focus 'find.7z - SnugZip$'
press ctrl+f
xdotool type needle; sleep 1
press Return # back to the list
press ctrl+a
press ctrl+e
focus '^Extract$'
press Return
until_true test -f "$tmp/find/find/deep/needle.txt" || fail 'the found file is not extracted'
sleep 1
[ ! -e "$tmp/find/find/other.txt" ] || fail 'a hidden file was selected'
echo 'ok search'
stop

# the next new archive has the format of the last one
echo x > "$tmp/find/again.txt"
start --add "$tmp/find/again.txt"
focus '^New archive$'
press Return
until_true "$z" t "$tmp/find/again.tar.gz" || fail 'the last format is not remembered'
echo 'ok the last format is remembered'
stop

# a black background
printf '[colors]\nblack=true\n' >> "$HOME/.config/SnugZip/SnugZip.conf"
start "$tmp/find/find.7z"
focus 'find.7z - SnugZip$'
black=$(pixels '#000000')
[ "$black" -gt 200000 ] || fail "the background is not black: $black pixels"
echo "ok black background: $black pixels"
stop
sed -i 's/^black=true$/black=false/' "$HOME/.config/SnugZip/SnugZip.conf"

# a file is dragged into another window, which opens it
mkdir "$tmp/drag"
(cd "$tmp/drag" && "$z" a -bso0 -bsp0 inner.7z ../src/sub && "$z" a -bso0 -bsp0 outer.7z inner.7z && rm inner.7z)
printf 'sidebar=false\n' > "$tmp/drag/settings"
sed -i "1i [General]" "$tmp/drag/settings"
cat "$tmp/drag/settings" >> "$HOME/.config/SnugZip/SnugZip.conf"
start "$tmp/drag/outer.7z"
focus 'outer.7z - SnugZip$'
source=$window
xdotool windowsize "$source" 600 500 windowmove "$source" 0 0; sleep 1
# the row of the file is where the picture changes when it is selected
import -window "$source" "$tmp/before.png"
press ctrl+a
import -window "$source" "$tmp/after.png"
row=$(convert "$tmp/before.png" "$tmp/after.png" -compose difference -composite -threshold 0 -format '%@' info:)
IFS='x+' read -r width height left top <<< "$row"
x=$((left + 60)) y=$((top + height / 2))
"$HOME/.local/bin/snugzip" > "$tmp/log2" 2>&1 & other=$!; pids+=($other)
focus '^SnugZip$'
xdotool windowsize "$window" 500 500 windowmove "$window" 700 100; sleep 1
xdotool windowactivate --sync "$source"; sleep 1
xdotool mousemove --window "$source" "$x" "$y" mousedown 1; sleep .5
for step in 1 2 3 4; do xdotool mousemove $((200 + step * 180)) 350; sleep .5; done
xdotool mousemove 950 350; sleep 1
xdotool mouseup 1
focus 'inner.7z - SnugZip$'
echo 'ok a file is dragged out of the window'
kill "$other"; wait "$other" 2>/dev/null || true
stop

start "$tmp/enc.7z"
focus '^Password$'
xdotool type wrong
press Return
focus '^Password$'
xdotool type secret
press Return
focus 'enc.7z - SnugZip$'
echo 'ok password'
stop

cd "$tmp"
"$HOME/.local/share/snugzip/install.sh" --uninstall
# mimeinfo.cache and intent.cache belong to the desktop: they stay, but without SnugZip
left=$(find "$HOME/.local" ! -type d ! -name mimeinfo.cache ! -name intent.cache)
if [ -d "$HOME/.local/share/applications" ] && grep -rqi snugzip "$HOME/.local/share/applications"; then
  fail 'a desktop index still names SnugZip'
fi
[ -z "$left" ] || fail "left after uninstall: $left"
[ ! -e "$HOME/.config/SnugZip" ] || fail 'the settings are left after uninstall'
echo 'ok uninstall'
