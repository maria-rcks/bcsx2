#!/bin/bash
# bcsx2 for a Mac with Apple silicon, in two halves.
#   on Linux:   tools/build-mac.sh DIR [FILE.elf...]   compiles it, and packs programs to try it with
#   on the Mac: DIR/run.sh          links it, measures bench/ee-int, -mem and -float, and compares
#                                   translated code with the interpreter in every packed program, up
#                                   to 0.3 s each and 30 s in all
#   on the Mac: DIR/bcsx2 --help    afterwards
# The Mac needs Apple's command line tools for the linker. Nothing is installed.
set -eu
out=$(realpath -m "$1"); shift
files=(); for f in "$@"; do files+=("$(realpath "$f")"); done
cd "$(dirname "$0")/.."
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
rm -rf "$out"; mkdir -p "$out/parts" "$out/programs"
blood --db "${MAC_STORE:-/tmp/bcsx2-mac-store}" build --target macos-arm64 --emit ir -o "$w/ir" >/dev/null
f=$(sed -n 's/^cflags: //p' "$w/ir/MANIFEST.txt")
ls "$w"/ir/*.ll | xargs -P "$(nproc)" -I{} sh -c "clang -c $f \$1 -o $out/parts/\$(basename \$1 .ll).o" _ {}
for x in "${files[@]}"; do cp "$x" "$out/programs/$(basename "$(dirname "$x")")-$(basename "$x")"; done
cat > "$out/run.sh" <<'END'
#!/bin/bash
# Links bcsx2 the first time, then takes at most 30 s, one program at a time and at low priority.
# The last line is the result.
cd "$(dirname "$0")"
renice -n 10 $$ >/dev/null 2>&1
[ -x bcsx2 ] || clang -O2 -Wl,-dead_strip parts/*.o -o bcsx2 || { echo "RESULT: it could not be linked"; exit 2; }
SECONDS=0
for p in int mem float; do
  for i in 1 2 3; do ./bcsx2 --within 1500 --log programs/bench-ee-$p.elf 2>&1 | grep "thousand instr" | sed "s/^/$p, translated: /"; done
  ./bcsx2 --within 1500 --interpret --log programs/bench-ee-$p.elf 2>&1 | grep "thousand instr" | sed "s/^/$p, interpreted: /"
done
same=0; bad=0; left=0
for p in programs/*.elf; do
  if [ $SECONDS -ge 28 ]; then left=$((left + 1)); continue; fi
  r=$(./bcsx2 --seconds 1 --within 300 --compare "$p" 2>&1 >/dev/null | tail -n 1)
  case $r in same*) same=$((same + 1)) ;; *) echo "FAIL $p: ${r:-no answer}"; bad=$((bad + 1)) ;; esac
done
echo "RESULT: $same programs do the same in translated code, $bad do not, $left not tried for lack of time ($SECONDS s)"
[ $bad = 0 ]
END
chmod +x "$out/run.sh"
du -sh "$out"
