#!/bin/bash
# The software renderer on a Mac with Apple silicon, in two halves.
#   on Linux:   tools/build-mac-play.sh DIR TAPE|FILE.elf|FILE.iso...   compiles bcsx2 and leaves DIR ready to copy
#   on the Mac: DIR/run.sh   links it, compares every field of each tape, and the last picture of each
#               program, with what this machine drew, and times cores against card. Nothing is installed.
#               The discs have to be SuperTux as in bench/game.sh, or Freedoom.
# Needs blood 0.0.22 and clang here, and Apple's command line tools there. BCSX2 names a build for this
# machine, or one is made. Record tapes with `bcsx2 --tape`, and only from programs that may be passed on.
set -eu
out=$(realpath -m "$1"); shift
[ $# -gt 0 ] || { sed -n 2,8p "$0"; exit 2; }
[ ! -e "$out" ] || { echo "$out is there already"; exit 2; }
tapes=(); for t in "$@"; do tapes+=("$(realpath "$t")"); done
cd "$(dirname "$0")/.."
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
mkdir -p "$out/o" "$out/tapes"
here=${BCSX2:-$w/here}
[ -n "${BCSX2:-}" ] || blood --db "$w/here-store" build -o "$here" >/dev/null &
own=$!
blood --db "${MAC_STORE:-$w/store}" build --target macos-arm64 --emit ir -o "$w/ir" >/dev/null
tools/mac-objects.sh "$w/ir" "$out/o"
cp src/app/mac.m src/app/library.m "$out/"
wait $own
mkdir -p "$out/programs"
for t in "${tapes[@]}"; do
  case $t in
    *.iso) mkdir -p "$out/games"; cp "$t" "$out/games/" ;;
    *.elf)
      n=$(basename "$t" .elf); cp "$t" "$out/programs/"
      "$here" --seconds 1 --hands 0 --png "$out/programs/$n.png" "$t" >/dev/null 2>&1 || true
      [ -f "$out/programs/$n.png" ] || { echo "$n shows no picture"; exit 1; } ;;
    *)
      n=$(basename "$t" .tape); gzip -c "$t" > "$out/tapes/$n.tape.gz"
      "$here" play --simple --sums "$t" > "$out/tapes/$n.sums" 2>/dev/null ;;
  esac
done
cat > "$out/run.sh" <<'END'
#!/bin/bash
# About a minute, at low priority. First whether the graphics card draws everything as Linux did, then
# how long the cores and the card need. The last line is the result.
cd "$(dirname "$0")" || exit 1
renice -n 5 $$ >/dev/null 2>&1
clang -O2 -fobjc-arc -Wno-deprecated-declarations -mmacosx-version-min=15.0 -Wl,-dead_strip mac.m library.m o/*.o -lobjc -o bcsx2 -framework ImageIO -framework Foundation -framework AppKit \
  -framework AudioToolbox -framework CoreAudio -framework GameController -framework Metal -framework QuartzCore -framework UniformTypeIdentifiers || { echo "RESULT: it could not be linked"; exit 2; }
SECONDS=0; same=0; bad=0
for z in tapes/*.tape.gz; do [ -f "${z%.gz}" ] || gunzip -k "$z"; done
check() {
  ./bcsx2 play --sums "${@:2}" "tapes/$1.tape" > out.txt 2> err.txt; code=$?
  if cmp -s out.txt "tapes/$1.sums"; then same=$((same + 1)); return; fi
  bad=$((bad + 1))
  echo "DIFFERENT $1 ${*:2}: ended with $code, $(diff out.txt "tapes/$1.sums" | grep -c '^>') of $(grep -c '' < "tapes/$1.sums") fields, the first is $(diff out.txt "tapes/$1.sums" | grep -m1 '^>' | cut -d' ' -f2)"
  head -c 1500 err.txt
}
# Once with Metal checking every call.
first=$(ls tapes/*.tape | head -n 1); first=$(basename "$first" .tape)
MTL_DEBUG_LAYER=1 MTL_SHADER_VALIDATION=1 ./bcsx2 play --sums --card "tapes/$first.tape" 2>&1 >/dev/null | grep -v "^[0-9]* fields\|Metal API Validation Enabled\|Metal GPU Validation Enabled" | head -n 20
# First the general shader draws until each pipeline is built, then all of them come from the folder.
rm -rf cache
for t in tapes/*.tape; do check "$(basename "$t" .tape)" --card --cache cache; done
for t in tapes/*.tape; do check "$(basename "$t" .tape)" --card --cache cache; done
for p in programs/*.elf; do
  [ -f "$p" ] || continue
  n=$(basename "$p" .elf); ./bcsx2 --seconds 1 --within 4000 --metal --png out.png "$p" >/dev/null 2>err.txt
  if cmp -s out.png "programs/$n.png"; then same=$((same + 1)); else bad=$((bad + 1)); echo "DIFFERENT $n in the emulator"; head -c 600 err.txt; fi
  rm -f out.png
done
echo "microseconds for the whole tape, best of 5: 3 more cores, graphics card, and the card's last round"
for t in tapes/*.tape; do
  n=$(basename "$t" .tape)
  case $n in random*|race*) continue;; esac
  printf "%-16s" "$n"
  for how in "--hands 3" "--card --cache cache"; do
    r=$(./bcsx2 play --times 5 $how "$t" 2>&1); printf " %8s" "$(sed -n 's/.* in \([0-9]*\) us$/\1/p' <<< "$r")"
  done
  echo "   $(sed -n 's/.*card: \(.*\) in [0-9]* us$/\1/p' <<< "$r")"
done
# From its start into play. Freedoom fires once a second, so that it goes on by itself.
game() {
  case $1 in
    *[Ff]reedoom*) parts="--part play:1900:3300 --seconds 55"; presses="--press 600:8 --press 606:0"
      for k in $(seq 900 60 3240); do presses="$presses --press $k:16384 --press $((k + 6)):0"; done ;;
    *) parts="--part title:901:1490 --part map:4301:4890 --part level:5061:9999 --seconds 90"
      presses="--press 1500:64 --press 1506:0 --press 1600:16384 --press 1606:0 --press 1680:16384 --press 1686:0 --press 4900:64 --press 4920:0 --press 5000:16384 --press 5006:0" ;;
  esac
  ./bcsx2 "${@:2}" $presses $parts --within 15000 --log --disc "$1" 2>&1 | grep -E "^(ms,|title|map|level|play) |thousand instr|card|^pipelines:"
}
for g in games/*.iso; do
  [ -f "$g" ] || continue
  rm -rf cache
  echo "== $g from its start, 3 more cores"; game "$g" --hands 3 --png cores.png
  echo "== the card, for the first time"; game "$g" --metal --cache cache --png card.png
  echo "== the card, for the second time"; game "$g" --metal --cache cache --png again.png
  for p in card again; do
    if cmp -s cores.png $p.png; then same=$((same + 1)); else bad=$((bad + 1)); echo "DIFFERENT last picture (right only if all runs came to the end)"; fi
  done
  # Opens a window and plays sound, so only when asked: WINDOW=1 DIR/run.sh
  if [ -n "${WINDOW:-}" ]; then
    for how in "--hands 3" "--metal --cache cache"; do
      echo "the same in a window without focus, 6 s at its own speed, $how"
      ./bcsx2 --background --mute $how --seconds 6 --part start:120:360 --disc "$g" 2>&1 | grep -E "^(ms,|start )|pictures in|card"
    done
  fi
done
echo "RESULT: $same comparisons are the same as on Linux, $bad are not ($SECONDS s)"
[ $bad = 0 ]
END
chmod +x "$out/run.sh"
du -sh "$out"
