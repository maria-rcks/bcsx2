#!/bin/bash
# bcsx2 for a Mac with Apple silicon, in two halves.
#   on Linux:   tools/build-mac.sh DIR [--game NAME IMAGE]... [FILE.elf...]
#               compiles it. Each --game also prepares an app that starts that disc by itself.
#               run.sh plays the first one
#   on the Mac: DIR/build.sh        links it and makes DIR/bcsx2.app, and DIR/NAME.app for the game
#   on the Mac: DIR/run.sh          builds if needed, then measures and compares for at most 40 s, at low
#                                   priority and without taking the keyboard. The last line is the result
# The Mac needs Apple's command line tools. Nothing is installed.
# Only source that tests/before-push.sh has passed goes into a package. UNTESTED=1 makes one all the same,
# for trying something, and its result says so.
set -eu
out=$(realpath -m "$1"); shift
games=()
while [ "${1:-}" = --game ]; do games+=("$2" "$(realpath "$3")"); shift 3; done
files=(); for f in "$@"; do files+=("$(realpath "$f")"); done
cd "$(dirname "$0")/.."
now=$(tests/before-push.sh source); passed=$(sed -n 's/^source //p' out/before-push 2>/dev/null || true)
if [ "$now" != "$passed" ] && [ -z "${UNTESTED:-}" ]; then echo "tests/before-push.sh hasn't passed for this source ($now, but ${passed:-nothing} has)" >&2; exit 1; fi
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
rm -rf "$out"; mkdir -p "$out/parts" "$out/programs"
tools/blood-ir.sh macos-arm64 "$w/ir" "${MAC_STORE:-}"
tools/mac-objects.sh "$w/ir" "$out/parts"
cp src/app/mac.m src/app/library.m LICENSE THIRD-PARTY.md "$out/"
if [ "$now" = "$passed" ]; then cp out/before-push "$out/tested"; else echo "source $now, NOT TESTED" > "$out/tested"; fi
for x in "${files[@]}"; do cp "$x" "$out/programs/$(basename "$(dirname "$x")")-$(basename "$x")"; done
mkdir "$out/games"
for ((i = 0; i < ${#games[@]}; i += 2)); do cp "${games[i + 1]}" "$out/games/${games[i]}.iso"; done
[ ${#games[@]} = 0 ] || ln -s "games/${games[0]}.iso" "$out/game.iso"

cp logo/bcsx2.icns "$out/"
cat > "$out/Info.plist" <<'END'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>bcsx2</string>
<key>CFBundleIconFile</key><string>bcsx2</string>
<key>CFBundleIdentifier</key><string>@ID@</string>
<key>CFBundleName</key><string>@NAME@</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.0.1</string>
<key>LSMinimumSystemVersion</key><string>15.0</string>
<key>NSHighResolutionCapable</key><true/>
<key>LSApplicationCategoryType</key><string>public.app-category.games</string>
<key>CFBundleDocumentTypes</key><array><dict>
<key>CFBundleTypeName</key><string>Disc image</string>
<key>CFBundleTypeRole</key><string>Viewer</string>
<key>LSHandlerRank</key><string>Alternate</string>
<key>CFBundleTypeExtensions</key><array><string>iso</string><string>chd</string><string>cso</string><string>cue</string></array>
</dict></array>
</dict></plist>
END

cat > "$out/build.sh" <<'END'
#!/bin/bash
# Links bcsx2 and makes the apps. About ten seconds.
set -e
cd "$(dirname "$0")"
clang -O2 -fobjc-arc -Wno-deprecated-declarations -mmacosx-version-min=15.0 -Wl,-dead_strip mac.m library.m parts/*.o -lobjc -o bcsx2 \
  -framework Foundation -framework AppKit -framework AudioToolbox -framework CoreAudio -framework GameController -framework ImageIO -framework Metal -framework QuartzCore -framework UniformTypeIdentifiers
app() {
  rm -rf "$1.app"; mkdir -p "$1.app/Contents/MacOS" "$1.app/Contents/Resources"
  cp bcsx2 "$1.app/Contents/MacOS/"; cp bcsx2.icns "$1.app/Contents/Resources/"
  sed "s/@NAME@/$1/; s/@ID@/$2/" Info.plist > "$1.app/Contents/Info.plist"
}
app bcsx2 dev.bcsx2.app
for g in games/*.iso; do
  [ -f "$g" ] || continue
  n=$(basename "$g" .iso); app "$n" "dev.bcsx2.$n"; cp "$g" "$n.app/Contents/Resources/start.iso"
done
# The linker has signed the program alone. This signs each finished app, resources too, for this Mac only: "-" is no
# certificate, so nothing is asked and no keychain is opened.
for a in *.app; do codesign --force --sign - "$a" 2>/dev/null && codesign --verify "$a" || { echo "$a could not be signed"; exit 1; }; done
END

cat > "$out/run.sh" <<'END'
#!/bin/bash
# Measures and compares, one thing at a time, at low priority. The last line is the result.
cd "$(dirname "$0")"
[ -x bcsx2 ] || ./build.sh || { echo "RESULT: it could not be built"; exit 2; }
SECONDS=0; : > windows
if [ -f game.iso ]; then
  echo "== the game as fast as it goes, from its start into the first level"
  nice -n 10 ./bcsx2 --press 1500:64 --press 1506:0 --press 1600:16384 --press 1606:0 --press 1680:16384 --press 1686:0 \
    --press 4900:64 --press 4920:0 --press 5000:16384 --press 5006:0 --seconds 90 --within 14000 --log \
    --part title:901:1490 --part map:4301:4890 --part level:5061:9999 --disc game.iso 2>&1 | grep -E "^(ms,|title|map|level)|thousand instr|^bcsx2:" || echo "FAIL the game didn't run"
  set -o pipefail
  echo "== the same at its own speed, in a window without focus or sound, for 5 s"
  # Without sound. The first five seconds are as somebody sees them who starts it, with the graphics card.
  ./bcsx2 --background --mute --seconds 5 --part start:120:300 --disc game.iso 2>&1 | grep -E "^(ms,|start )|pictures in|^bcsx2:" | tee -a windows || echo "FAIL the window didn't run"
  echo "== and at twice the resolution, with a rest of a second after 60 pictures, as if it had been minimised"
  ./bcsx2 --background --mute --scale 2 --rest-at 60 --seconds 5 --part start:120:300 --disc game.iso 2>&1 | grep -E "^start |pictures in|^bcsx2:" | tee -a windows || echo "FAIL the window didn't run"
  echo "== and with the processor's cores"
  ./bcsx2 --background --mute --hands 3 --seconds 5 --part start:120:300 --disc game.iso 2>&1 | grep -E "^start |pictures in|^bcsx2:" | tee -a windows || echo "FAIL the window didn't run"
  # Another game may show its first picture at once, before a slow window would be there.
  for g in games/*.iso; do
    [ "$g" -ef game.iso ] && continue
    echo "== the first three seconds of $(basename "$g" .iso)"
    ./bcsx2 --background --mute --seconds 3 --disc "$g" 2>&1 | grep -E "pictures in|^bcsx2:" | tee -a windows || echo "FAIL the window didn't run"
  done
  set +o pipefail
fi
# On slow cores is no failure: that is where macOS saves the battery, and light work is right there. Late is one. A single
# late picture happens at a start.
sed -n 's/^[0-9]* pictures in [0-9]* ms: \([0-9]*\) not ready in time.*/\1/p' windows | while read -r n; do [ "$n" -le 3 ] || echo "FAIL $n pictures late in a window"; done
for p in int long mem float; do
  [ -f programs/bench-ee-$p.elf ] && nice -n 10 ./bcsx2 --within 1500 --log programs/bench-ee-$p.elf 2>&1 | grep "thousand instr" | sed "s/^/$p: /"
done
# Our own program for the kernel says itself what is right: tests/kernel. Its memory maps take another way on a Mac than on Linux.
if [ -f programs/kernel-calls.elf ]; then
  own=$(./bcsx2 --seconds 10 programs/kernel-calls.elf 2>/dev/null); grep '^WRONG' <<< "$own" | sed 's/^/FAIL kernel: /'
  grep -q '^done' <<< "$own" || echo "FAIL the kernel's program didn't come to its end"; echo "kernel: $(grep -c '^ok' <<< "$own") right"
fi
same=0; bad=0; left=0
for p in programs/*.elf; do
  [ -f "$p" ] || continue
  if [ $SECONDS -ge 38 ]; then left=$((left + 1)); continue; fi
  r=$(nice -n 10 ./bcsx2 --seconds 1 --within 200 --compare "$p" 2>&1 >/dev/null | tail -n 1)
  case $r in same*) same=$((same + 1)) ;; *) echo "FAIL $p: ${r:-no answer}"; bad=$((bad + 1)) ;; esac
done
echo "tested before: $(paste -sd" " tested)"
echo "RESULT: $same programs do the same in translated code, $bad do not, $left not tried for lack of time ($SECONDS s)"
[ $bad = 0 ]
END
chmod +x "$out/run.sh" "$out/build.sh"
du -sh "$out"
