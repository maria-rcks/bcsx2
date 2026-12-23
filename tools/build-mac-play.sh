#!/bin/bash
# The software renderer on a Mac with Apple silicon, in two halves.
#   on Linux:   tools/build-mac-play.sh DIR TAPE...   compiles bcsx2 and leaves DIR ready to copy
#   on the Mac: DIR/run.sh                            links it, compares every field of each tape with what
#               this machine drew, and times it. Nothing is installed.
# Needs blood 0.0.19 and clang here, and Apple's command line tools there. BCSX2 names a build for this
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
cp src/app/mac.m "$out/"
wait $own
for t in "${tapes[@]}"; do
  n=$(basename "$t" .tape)
  gzip -c "$t" > "$out/tapes/$n.tape.gz"
  "$here" play --sums "$t" > "$out/tapes/$n.sums" 2>/dev/null
done
cat > "$out/run.sh" <<'END'
#!/bin/bash
# At most 50 seconds, at low priority. First whether every field is the same as on Linux, drawn by the
# cores and by the graphics card, then how long each needs. The last line is the result.
cd "$(dirname "$0")" || exit 1
renice -n 5 $$ >/dev/null 2>&1
clang -O2 -fobjc-arc -Wno-deprecated-declarations -mmacosx-version-min=15.0 -Wl,-dead_strip mac.m o/*.o -lobjc -o bcsx2 -framework Foundation -framework AppKit \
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
for t in tapes/*.tape; do n=$(basename "$t" .tape); check "$n" --card; [ $SECONDS -gt 20 ] || check "$n" --hands 3; done
echo "microseconds for the whole tape, best of 5: one core, 3 more cores, graphics card"
for t in tapes/*.tape; do
  n=$(basename "$t" .tape); [ $SECONDS -gt 45 ] && break
  case $n in random*|race*) continue;; esac
  printf "%-16s" "$n"
  for how in "--hands 0" "--hands 3" "--card"; do
    r=$(./bcsx2 play --times 5 $how "$t" 2>&1); printf " %8s" "$(sed -n 's/.* in \([0-9]*\) us$/\1/p' <<< "$r")"
  done
  echo "   $(sed -n 's/.*, \([0-9]* waits.*\) in [0-9]* us$/\1/p' <<< "$r")"
done
echo "RESULT: $same comparisons are the same as on Linux, $bad are not ($SECONDS s)"
[ $bad = 0 ]
END
chmod +x "$out/run.sh"
du -sh "$out"
