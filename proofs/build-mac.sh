#!/bin/bash
# The proofs for a Mac with Apple silicon, in two halves.
#   on Linux:   proofs/build-mac.sh DIR     compiles them all at once and leaves DIR ready to copy
#   on the Mac: DIR/run.sh                  links them, runs them and prints what each found (about a minute),
#               or only those you name: DIR/run.sh pace
# The Mac needs Apple's command line tools for its linker. Nothing is installed.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
out=$(realpath -m "$1"); rm -rf "$out"; mkdir -p "$out"
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
names="jit memory metal pace"
one() {
  mkdir -p "$out/$1"
  cd "$here/$1"
  blood --db "$w/store-$1" build --target macos-arm64 --emit ir -o "$w/$1" >/dev/null
  f=$(sed -n 's/^cflags: //p' "$w/$1/MANIFEST.txt")
  ls "$w/$1"/*.ll | xargs -P 2 -I{} sh -c "clang -c $f \$1 -o $out/$1/\$(basename \$1 .ll).o" _ {}
}
pids=
for n in $names; do one "$n" & pids="$pids $!"; done
for p in $pids; do wait "$p"; done
cat > "$out/run.sh" <<'END'
#!/bin/bash
cd "$(dirname "$0")"
s=0
for n in ${*:-jit memory metal pace}; do
  echo "== $n"
  f=; [ $n = metal ] && f="-framework Foundation -framework Metal"
  clang -O2 -Wl,-dead_strip $n/*.o $f -lobjc -o $n/$n && ./$n/$n || { echo "FAILED: $n"; s=1; }
done
exit $s
END
chmod +x "$out/run.sh"
du -sh "$out"
