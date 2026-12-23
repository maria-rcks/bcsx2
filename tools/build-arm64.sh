#!/bin/bash
# Build bcsx2 for arm64 Linux on x86-64, to test the arm64 half of the recompiler under qemu.
# usage: tools/build-arm64.sh OUT      leaves OUT, a script that runs it, and OUT.bin
# JOINED=1 compiles all units as one, as the Mac's build does.
# Needs blood 0.0.19, clang, lld, qemu-aarch64 and the arm64 glibc of the distribution.
set -eu
out=$(realpath -m "$1")
cd "$(dirname "$0")/.."
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
blood --db "${ARM_STORE:-/tmp/bcsx2-arm-store}" build --target linux-arm64 --emit ir -o "$w/ir" >/dev/null
f=$(sed -n 's/^cflags: //p' "$w/ir/MANIFEST.txt"); mkdir "$w/o"
if [ -n "${JOINED:-}" ]; then llvm-link "$w"/ir/*.ll -o "$w/all.bc"; clang -c $f "$w/all.bc" -o "$w/o/all.o"; else
ls "$w"/ir/*.ll | xargs -P "$(nproc)" -I{} sh -c "clang -c $f \$1 -o $w/o/\$(basename \$1 .ll).o" _ {}
fi
clang --target=aarch64-linux-gnu -O2 -c src/app/none.c -o "$w/o/none.o"
clang --target=aarch64-linux-gnu -fuse-ld=lld "$w"/o/*.o -lm -lpthread -o "$out.bin"
printf '#!/bin/sh\nexec qemu-aarch64 -L /usr/aarch64-linux-gnu "%s" "$@"\n' "$out.bin" > "$out"
chmod +x "$out"
