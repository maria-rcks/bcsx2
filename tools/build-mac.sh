#!/bin/bash
# bcsx2 for a Mac with Apple silicon, in two halves.
#   on Linux:   tools/build-mac.sh DIR [FILE.elf...]   compiles it, and packs programs to try it with
#   on the Mac: DIR/run.sh          links it, compares translated code with the interpreter in every
#                                   packed program, and measures the programs named ee-*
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
cd "$(dirname "$0")"
clang -O2 -Wl,-dead_strip parts/*.o -o bcsx2 || exit 2
s=0; n=0
for p in programs/*.elf; do
  r=$(./bcsx2 --seconds 1 --compare "$p" 2>&1 >/dev/null | tail -n 1)
  case $r in same*) n=$((n + 1)) ;; *) echo "FAIL $p: ${r:-no answer}"; s=1 ;; esac
done
echo "$n of $(ls programs/*.elf | wc -l | tr -d ' ') programs do the same in translated code"
for p in programs/*ee-*.elf; do
  echo "== $p"
  for i in 1 2 3; do ./bcsx2 --seconds 60 --log "$p" 2>&1 | grep -E "thousand instr|^(integers|memory|floats)"; done
  echo "interpreted:"; ./bcsx2 --seconds 60 --interpret --log "$p" 2>&1 | grep "thousand instr"
done
exit $s
END
chmod +x "$out/run.sh"
du -sh "$out"
