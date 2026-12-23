#!/bin/bash
# Compiles bcsx2 for another system as far as LLVM's language. For the other scripts here.
# usage: tools/blood-ir.sh TARGET OUT [STORE [SOURCE]]
# blood keeps what it knows in a store. One that belongs to another checkout makes it build that one's source, with no
# more than a warning. So each checkout has its own, and that warning is an error here.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
store=${3:-/tmp/bcsx2-$1${NAMED:+-$NAMED}-$(cksum <<< "$here" | cut -d' ' -f1)}
cd "${4:-$here}"
said=$(blood --db "$store" build --target "$1" --emit ir -o "$2" 2>&1) || { echo "$said" >&2; exit 1; }
if grep "belongs to workspace" <<< "$said" >&2; then echo "$store belongs to other source. Delete it, or name another." >&2; exit 1; fi
