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
f=$(sed -n 's/^cflags: //p' "$w/ir/MANIFEST.txt")
ls "$w"/ir/*.ll | xargs -P "$(nproc)" -I{} sh -c "clang -c $f \$1 -o $out/o/\$(basename \$1 .ll).o" _ {}
wait $own
for t in "${tapes[@]}"; do
  n=$(basename "$t" .tape)
  gzip -c "$t" > "$out/tapes/$n.tape.gz"
  "$here" play --sums "$t" > "$out/tapes/$n.sums" 2>/dev/null
done
cat > "$out/run.sh" <<'END'
#!/bin/bash
# About half a minute. The last line says whether every field is right.
cd "$(dirname "$0")" || exit 1
clang -O2 -Wl,-dead_strip o/*.o -lobjc -o bcsx2 || exit 1
wrong=0
echo "microseconds for the whole tape, best of 5, with 0 to 6 more cores"
for z in tapes/*.tape.gz; do
  t=${z%.gz}; n=$(basename "$t" .tape)
  [ -f "$t" ] || gunzip -k "$z"
  for h in 0 6; do ./bcsx2 play --sums --hands $h "$t" 2>/dev/null | cmp -s - "tapes/$n.sums" || { wrong=$((wrong + 1)); echo "DIFFERENT $n with $h"; }; done
  printf "%-16s" "$n"
  for h in 0 1 2 3 4 5 6; do printf " %8s" "$(./bcsx2 play --times 5 --hands $h "$t" 2>&1 | sed -n 's/.* in \([0-9]*\) us$/\1/p')"; done
  echo
done
[ $wrong = 0 ] && echo "every field is the same as on Linux" || echo "$wrong comparisons failed"
exit $((wrong > 0))
END
chmod +x "$out/run.sh"
du -sh "$out"
