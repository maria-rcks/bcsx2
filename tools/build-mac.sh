#!/bin/bash
# bcsx2 for a Mac with Apple silicon, in two halves.
#   on Linux:   tools/build-mac.sh DIR [--game NAME IMAGE] [FILE.elf...]
#               compiles it. With --game it also prepares an app that starts that disc by itself.
#   on the Mac: DIR/build.sh        links it and makes DIR/bcsx2.app, and DIR/NAME.app for the game
#   on the Mac: DIR/run.sh          builds if needed, then measures and compares for at most 40 s, at low
#                                   priority and without taking the keyboard. The last line is the result
# The Mac needs Apple's command line tools. Nothing is installed.
set -eu
out=$(realpath -m "$1"); shift
name=; image=
[ "${1:-}" = --game ] && { name=$2; image=$(realpath "$3"); shift 3; }
files=(); for f in "$@"; do files+=("$(realpath "$f")"); done
cd "$(dirname "$0")/.."
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
rm -rf "$out"; mkdir -p "$out/parts" "$out/programs"
blood --db "${MAC_STORE:-/tmp/bcsx2-mac-store}" build --target macos-arm64 --emit ir -o "$w/ir" >/dev/null
f=$(sed -n 's/^cflags: //p' "$w/ir/MANIFEST.txt")
ls "$w"/ir/*.ll | xargs -P "$(nproc)" -I{} sh -c "clang -c $f \$1 -o $out/parts/\$(basename \$1 .ll).o" _ {}
cp src/app/mac.m LICENSE THIRD-PARTY.md "$out/"
for x in "${files[@]}"; do cp "$x" "$out/programs/$(basename "$(dirname "$x")")-$(basename "$x")"; done
[ -z "$name" ] || { cp "$image" "$out/game.iso"; echo "$name" > "$out/game.name"; }

cat > "$out/Info.plist" <<'END'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>bcsx2</string>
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
<key>CFBundleTypeExtensions</key><array><string>iso</string><string>chd</string><string>cso</string></array>
</dict></array>
</dict></plist>
END

cat > "$out/build.sh" <<'END'
#!/bin/bash
# Links bcsx2 and makes the apps. About ten seconds.
set -e
cd "$(dirname "$0")"
clang -O2 -fobjc-arc -Wno-deprecated-declarations -mmacosx-version-min=15.0 -Wl,-dead_strip mac.m parts/*.o -o bcsx2 \
  -framework AppKit -framework AudioToolbox -framework CoreAudio -framework GameController -framework Metal -framework QuartzCore -framework UniformTypeIdentifiers
app() {
  rm -rf "$1.app"; mkdir -p "$1.app/Contents/MacOS" "$1.app/Contents/Resources"
  cp bcsx2 "$1.app/Contents/MacOS/"
  sed "s/@NAME@/$1/; s/@ID@/$2/" Info.plist > "$1.app/Contents/Info.plist"
}
app bcsx2 dev.bcsx2.app
if [ -f game.iso ]; then n=$(cat game.name); app "$n" dev.bcsx2.game; cp game.iso "$n.app/Contents/Resources/start.iso"; fi
END

cat > "$out/run.sh" <<'END'
#!/bin/bash
# Measures and compares, one thing at a time, at low priority. The last line is the result.
cd "$(dirname "$0")"
[ -x bcsx2 ] || ./build.sh || { echo "RESULT: it could not be built"; exit 2; }
SECONDS=0
if [ -f game.iso ]; then
  echo "== the game as fast as it goes, from its start into the first level"
  nice -n 10 ./bcsx2 --press 1500:64 --press 1506:0 --press 1600:16384 --press 1606:0 --press 1680:16384 --press 1686:0 \
    --press 4900:64 --press 4920:0 --press 5000:16384 --press 5006:0 --seconds 90 --within 14000 --log \
    --part title:901:1490 --part map:4301:4890 --part level:5061:9999 --disc game.iso 2>&1 | grep -E "^(ms,|title|map|level)|thousand instr"
  echo "== the same at its own speed, in a window without focus, for 15 s"
  ./bcsx2 --background --seconds 15 --part start:120:900 --disc game.iso 2>&1 | grep -E "^(ms,|start )|pictures in"
  closed=$?
fi
for p in int mem float; do
  [ -f programs/bench-ee-$p.elf ] && nice -n 10 ./bcsx2 --within 1500 --log programs/bench-ee-$p.elf 2>&1 | grep "thousand instr" | sed "s/^/$p: /"
done
same=0; bad=0; left=0
for p in programs/*.elf; do
  [ -f "$p" ] || continue
  if [ $SECONDS -ge 38 ]; then left=$((left + 1)); continue; fi
  r=$(nice -n 10 ./bcsx2 --seconds 1 --within 200 --compare "$p" 2>&1 >/dev/null | tail -n 1)
  case $r in same*) same=$((same + 1)) ;; *) echo "FAIL $p: ${r:-no answer}"; bad=$((bad + 1)) ;; esac
done
echo "RESULT: $same programs do the same in translated code, $bad do not, $left not tried for lack of time ($SECONDS s)"
[ $bad = 0 ]
END
chmod +x "$out/run.sh" "$out/build.sh"
du -sh "$out"
