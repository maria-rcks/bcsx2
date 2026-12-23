#!/bin/bash
# Checks src/app/mac.m on Linux as far as that goes: clang reads it with stand-ins for Apple's headers
# (apple.h). Finds what is there twice, missing or of the wrong type. A second, for every change and merge.
set -eu
here=$(cd "$(dirname "$0")" && pwd); w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
file=${1:-$here/../../src/app/mac.m}
grep -oE '^#(import|include) <[^>]*/[^>]*>' "$file" | sed 's/.*<\(.*\)>/\1/' | while read -r h; do
  mkdir -p "$w/$(dirname "$h")"; echo '#include "apple.h"' > "$w/$h"
done
clang -x objective-c -std=gnu11 -D_GNU_SOURCE -fblocks -fobjc-arc -fobjc-runtime=macosx-15.0 -fsyntax-only -Wall -Wextra -Wno-unused-parameter \
  -Wno-missing-field-initializers -Wno-deprecated-declarations -Wno-objc-root-class -Wno-nullability-completeness -Werror -I "$w" -I "$here" "$file"
# Every call that the Blood side names has to be in both files.
need=$(grep -oE '"bcsx2_app_[a-z_]*"' "$here/../../src/app/app.blood" | tr -d '"' | sort -u)
for f in mac.m none.c; do
  for x in $need; do grep -qE "^[a-z0-9_]+ $x\(" "$here/../../src/app/$f" || { echo "$f has no $x"; exit 1; }; done
done
echo "mac.m reads well, and has all $(wc -w <<< "$need") calls"
