#!/bin/bash
# The vector units on a Mac with Apple silicon, in two halves.
#   on Linux:   tools/build-mac-vu.sh DIR vu1.elf [FILE.elf...]   compiles the random tests with bcsx2
#   on the Mac: DIR/run.sh    links it, runs the seeds, random programs and instructions, VU1 under full
#                             load, and 2 s of each program. At most 40 s, no window, nothing installed
# The first program has to be ps2sdk's `vu1` sample. The Mac needs Apple's command line tools.
set -eu
out=$(realpath -m "$1"); shift
[ $# -gt 0 ] || { sed -n 2,7p "$0"; exit 2; }
files=(); for f in "$@"; do files+=("$(realpath "$f")"); done
cd "$(dirname "$0")/.."
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
rm -rf "$out"; mkdir -p "$out/parts" "$out/programs"
tests/vu/run.sh source "$w/src"
(cd "$w/src" && blood --db "${MAC_STORE:-/tmp/bcsx2-mac-vu-store}" build --target macos-arm64 --emit ir -o "$w/ir" >/dev/null)
f=$(sed -n 's/^cflags: //p' "$w/ir/MANIFEST.txt")
ls "$w"/ir/*.ll | xargs -P "$(nproc)" -I{} sh -c "clang -c $f \$1 -o $out/parts/\$(basename \$1 .ll).o" _ {}
cp "${files[@]}" "$out/programs/"
grep -v '^#' tests/vu/seeds | awk '{print $1, $2, $3}' > "$out/seeds"
echo "$(basename "${files[0]}")" > "$out/load"
cat > "$out/run.sh" <<'END'
#!/bin/bash
# At most 40 s. The speed is measured at normal priority, alone and in a few seconds, because at a low one
# macOS may use a slow core. Everything after it runs at low priority. The last line is the result.
cd "$(dirname "$0")" || exit 2
[ -x bcsx2 ] || clang -O2 -Wl,-dead_strip parts/*.o -lobjc -o bcsx2 || { echo "RESULT: it could not be linked"; exit 2; }
SECONDS=0
rm -rf out; mkdir out
# First what is measured, with nothing beside it.
./bcsx2 load "programs/$(cat load)" 5 2>&1 | grep "full load"
echo "on $(sysctl -n machdep.cpu.brand_string 2>/dev/null || uname -m), load $(uptime | sed 's/.*averages*: *//')"
for p in programs/*.elf; do echo "$(basename "$p"), 2 s of console time: $(./bcsx2 --seconds 2 --within 6000 --log "$p" 2>&1 | grep -o 'in [0-9]* ms' | head -n 1)"; done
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
  echo "RESULT: DIFFERENT from the interpreter in $(tr '\n' ',' < out/bad) after $sum ($SECONDS s)"; exit 1
fi
echo "RESULT: no difference in $sum, and $(wc -l < seeds | tr -d ' ') old seeds ($SECONDS s)"
END
chmod +x "$out/run.sh"
du -sh "$out"
