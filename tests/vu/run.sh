#!/bin/bash
# The vector units against their interpreter: random programs and random instructions.
# usage: tests/vu/run.sh [short | long | build OUT | source DIR]
#   short  the seeds that once found a mistake, and new programs for half a minute (for every change)
#   long   20 times as many
#   build  only the test program: OUT programs SEED COUNT, OUT instructions SEED COUNT, OUT load FILE.elf
#   source only its source, for tools/build-mac-vu.sh
# Runs in as many parts as there are processors. SEED=N begins with another seed.
set -eu
here=$(cd "$(dirname "$0")/../.." && pwd)
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
source_to() {
  mkdir -p "$1"; cp -r "$here/src" "$here/package.blood" "$1/"
  sed -i '/args\[0\] == "play"/a\    if args.len() > 1 \&\& (args[0] == "programs" || args[0] == "instructions" || args[0] == "load") { provide { std.Unsafe } { provide { Host, HostLinux, HostMac, HostFile, Code, Signals, CacheLinux, CacheMac } { return by_chance(args) } } }' "$1/src/main.blood"
  cp "$here/tests/vu/random.blood" "$1/src/by_chance.blood"
}
build() {
  source_to "$w/src"
  (cd "$w/src" && blood --db "${VU_STORE:-/tmp/bcsx2-vu-store}" build -o "$1" | grep -v '^ok' || true)
}
case ${1:-short} in
  build) build "$(realpath -m "$2")"; exit ;;
  source) source_to "$2"; exit ;;
  short) n=1 ;;
  long) n=20 ;;
  *) sed -n 2,9p "$0"; exit 2 ;;
esac
build "$w/test"
seed=${SEED:-1000}
{
  grep -v '^#' "$here/tests/vu/seeds" | awk '{print $1, $2, $3}'
  for i in $(seq "$(nproc)"); do echo "programs $((seed + i)) $((15000 * n))"; done
  for i in $(seq "$(nproc)"); do echo "instructions $((seed + i)) $((2500 * n))"; done
} | xargs -P "$(nproc)" -L 1 "$w/test" > "$w/out" 2>&1 || { grep -A 60 WRONG "$w/out" | head -n 70; echo "The units differ from their interpreter."; exit 1; }
awk '/^programs/ {p += $4; b += $5} /^instructions/ {r += $4; d += $13; q += $15} END {print p, "programs with", b, "blocks,", r, "instructions,", d, "divisions and", q, "roots: no difference"}' "$w/out"
