#!/bin/bash
# Checks src/app/mac.m and library.m on Linux as far as that goes: clang reads them with stand-ins for Apple's headers
# (apple.h, and apple-library.h). Finds what is there twice, missing or of the wrong type. A second, for every change and merge.
set -eu
here=$(cd "$(dirname "$0")" && pwd); w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
app=$here/../../src/app
reads() {
  rm -rf "$w/in"; mkdir "$w/in"
  grep -oE '^#(import|include) <[^>]*/[^>]*>' "$1" | sed 's/.*<\(.*\)>/\1/' | grep -v '^sys/resource.h' | while read -r h; do
    mkdir -p "$w/in/$(dirname "$h")"; echo "#include \"$2\"" > "$w/in/$h"
  done
  clang -x objective-c -std=gnu11 -D_GNU_SOURCE -fblocks -fobjc-arc -fobjc-runtime=macosx-15.0 -fsyntax-only -Wall -Wextra -Wno-unused-parameter \
    -Wno-missing-field-initializers -Wno-deprecated-declarations -Wno-objc-root-class -Wno-nullability-completeness -Werror ${3:-} -I "$w/in" -I "$here" "$1"
}
if [ $# -gt 0 ]; then reads "$1" apple.h; exit; fi
mkdir -p "$w/in"; reads "$app/mac.m" apple.h
# Apple's own declarations say more about protocols than the stand-ins do.
reads "$app/library.m" apple-library.h "-Wno-objc-protocol-property-synthesis -Wno-objc-property-implementation"
# Every call that the Blood side names has to be in both files.
has_all() {
  need=$(grep -oE "\"$1_[a-z_]*\"" "$app/$2" | tr -d '"' | sort -u)
  for f in $3 $4; do for x in $need; do grep -qE "^[a-z0-9_]+ $x\(" "$app/$f" || { echo "$f has no $x"; exit 1; }; done; done
  echo "$3 reads well, and has all $(wc -w <<< "$need") calls"
}
has_all bcsx2_app app.blood mac.m none.c
has_all bcsx2_library library.blood library.m no_library.c
