#!/bin/bash
# Build one proof for this processor and for arm64 Linux, and run both.
# usage: proofs/build-linux.sh NAME      needs blood 0.0.19, clang, lld, qemu-aarch64 and arm64 glibc
set -eu
cd "$(dirname "$0")/$1"
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
native() { blood build -o "$w/x64" && "$w/x64"; }
cross() {
  blood --db "$w/store" build --target linux-arm64 --emit ir -o "$w/ir" >/dev/null
  f=$(sed -n 's/^cflags: //p' "$w/ir/MANIFEST.txt"); mkdir "$w/o"
  ls "$w"/ir/*.ll | xargs -P "$(nproc)" -I{} sh -c "clang -c $f \$1 -o $w/o/\$(basename \$1 .ll).o" _ {}
  clang --target=aarch64-linux-gnu -fuse-ld=lld "$w"/o/*.o -lm -lpthread -o "$w/arm64"
  qemu-aarch64 -L /usr/aarch64-linux-gnu "$w/arm64"
}
native > "$w/a" 2>&1 & a=$!
cross > "$w/b" 2>&1 & b=$!
s=0; wait $a || s=1; wait $b || s=1
echo "== this processor"; cat "$w/a"; echo "== arm64 under qemu (its times mean nothing)"; cat "$w/b"
exit $s
