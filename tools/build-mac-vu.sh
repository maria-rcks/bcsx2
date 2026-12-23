#!/bin/bash
# The vector units on a Mac with Apple silicon, in two halves.
#   on Linux:   tools/build-mac-vu.sh DIR vu1.elf [FILE...]   compiles the random tests with bcsx2
#   on the Mac: DIR/run.sh    links it, runs the seeds, random programs and instructions, VU1 under full
#                             load, and 4 s of each program with what each part of the console took per
#                             picture. At most 40 s, no window, nothing installed
# The first program has to be ps2sdk's `vu1` sample. Files that aren't programs lie beside them. The Mac needs Apple's command line tools.
set -eu
out=$(realpath -m "$1"); shift
[ $# -gt 0 ] || { sed -n 2,9p "$0"; exit 2; }
files=(); for f in "$@"; do files+=("$(realpath "$f")"); done
cd "$(dirname "$0")/.."
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
rm -rf "$out"; mkdir -p "$out/parts" "$out/programs"
tests/vu/run.sh source "$w/src"
(cd "$w/src" && blood --db "${MAC_STORE:-/tmp/bcsx2-mac-vu-store}" build --target macos-arm64 --emit ir -o "$w/ir" >/dev/null)
tools/mac-objects.sh "$w/ir" "$out/parts"
cp src/app/mac.m "$out/"
cp "${files[@]}" "$out/programs/"
grep -v '^#' tests/vu/seeds | awk '{print $1, $2, $3}' > "$out/seeds"
echo "$(basename "${files[0]}")" > "$out/load"
cat > "$out/run.sh" <<'END'
#!/bin/bash
# At most 40 s. The speed is measured at normal priority, alone and in a few seconds, because at a low one
# macOS may use a slow core. Everything after it runs at low priority. The last line is the result.
cd "$(dirname "$0")" || exit 2
[ -x bcsx2 ] || clang -O2 -fobjc-arc -Wno-deprecated-declarations -mmacosx-version-min=15.0 -Wl,-dead_strip mac.m parts/*.o -lobjc -o bcsx2 -framework Foundation -framework AppKit \
  -framework AudioToolbox -framework CoreAudio -framework GameController -framework Metal -framework QuartzCore -framework UniformTypeIdentifiers || { echo "RESULT: it could not be linked"; exit 2; }
SECONDS=0
rm -rf out; mkdir out
# First what is measured, with nothing beside it.
./bcsx2 load "programs/$(cat load)" 5 2>&1 | grep "full load"
echo "on $(sysctl -n machdep.cpu.brand_string 2>/dev/null || uname -m), load $(uptime | sed 's/.*averages*: *//')"
for p in programs/*.elf; do n=$(basename "$p" .elf); ./bcsx2 --seconds 4 --within 4000 --part "$n:120:240" "$p" 2>/dev/null | grep -E "^(ms,|$n )" | cut -c1-90 | sed "${head:-}"; head=1d; done
renice -n 10 $$ >/dev/null 2>&1
left=$((32 - SECONDS)); [ $left -gt 20 ] && left=20
if [ $left -lt 2 ]; then echo "RESULT: no time was left for the random programs"; exit 1; fi
n=0
while read -r kind seed count; do n=$((n + 1)); ./bcsx2 "$kind" "$seed" "$count" 10 > "out/seed$n" 2>&1 || echo "$kind $seed" >> out/bad; done < seeds &
for i in 1 2 3 4; do (./bcsx2 programs $((500 + i)) 1000000 $left > "out/p$i" 2>&1 || echo "programs $((500 + i))" >> out/bad) & done
for i in 1 2; do (./bcsx2 instructions $((500 + i)) 1000000 $left > "out/i$i" 2>&1 || echo "instructions $((500 + i))" >> out/bad) & done
wait
sum=$(cat out/p* out/i* | awk '/^programs/ {p += $4; b += $5} /^instructions/ {r += $4; d += $13} END {print p + 0, "programs with", b + 0, "blocks,", r + 0, "instructions and", d + 0, "divisions"}')
if [ -f out/bad ]; then
  grep -h -A 6 WRONG out/seed* out/p* out/i* | head -n 40
  # A test that ended without a word about a difference says here why.
  for f in out/seed* out/p* out/i*; do grep -qE "WRONG|^programs|^instructions" "$f" || echo "$f ended early: $(tail -n 3 "$f")"; done
  echo "RESULT: DIFFERENT from the interpreter in $(tr '\n' ',' < out/bad) after $sum ($SECONDS s)"; exit 1
fi
echo "RESULT: no difference in $sum, and $(wc -l < seeds | tr -d ' ') old seeds ($SECONDS s)"
END
chmod +x "$out/run.sh"
du -sh "$out"
