#!/bin/bash
# Compiles what `blood build --target macos-arm64 --emit ir -o IR` wrote into objects for a Mac.
# usage: tools/mac-objects.sh IR OUT
# Blood 0.0.19 lets clang merge the slots that hold the names of messages, and reaches them by counting.
# Apple's linker sorts those slots, so messages would go out under wrong names. The next version of
# Blood does this by itself (#1460). Until then every Mac build has to go through here.
set -eu
f="$(sed -n 's/^cflags: //p' "$1/MANIFEST.txt") -mno-global-merge"
mkdir -p "$2"
# All units as one, because Blood compiles them apart: without this, every single read of the console's
# memory is a call. SEPARATE=1 compiles them apart, which is faster to build.
link=$(command -v llvm-link || ls /usr/bin/llvm-link-* 2>/dev/null | tail -n 1)
if [ -n "${SEPARATE:-}" ] || [ -z "$link" ]; then
  ls "$1"/*.ll | xargs -P "${JOBS:-$(nproc)}" -I{} sh -c "clang -c $f \$1 -o $2/\$(basename \$1 .ll).o" _ {}
else
  "$link" "$1"/*.ll -o "$1/all.bc" && clang -c $f "$1/all.bc" -o "$2/all.o"
fi
nm=$(command -v llvm-nm || ls /usr/bin/llvm-nm-* 2>/dev/null | tail -n 1)
[ -n "$nm" ] || { echo "FAIL  llvm-nm is needed to check the objects"; exit 1; }
"$nm" "$2"/*.o > "$2/names"
merged=$(grep -c MergedGlobals "$2/names" || true); rm "$2/names"
if [ "$merged" != 0 ]; then echo "FAIL  names of messages are merged"; exit 1; fi
