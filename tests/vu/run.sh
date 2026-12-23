#!/bin/bash
# The vector units against their interpreter: random programs and random instructions.
# usage: tests/vu/run.sh [short | long | arm64 | build OUT | source DIR]
#   short  the seeds that once found a mistake, and new programs for half a minute (for every change)
#   long   20 times as many
#   arm64  the seeds and a few new programs in the arm64 code, under qemu
#   build  only the test program: OUT programs SEED COUNT, OUT instructions SEED COUNT, OUT macros SEED
#          COUNT (COP2 in the main processor's blocks), OUT kicks SEED COUNT (packets behind another path and
#          FLUSH), OUT load FILE.elf
#   source only its source, for tools/build-mac-vu.sh
# Runs in as many parts as there are processors. SEED=N begins with another seed.
set -eu
here=$(cd "$(dirname "$0")/../.." && pwd)
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
source_to() {
  mkdir -p "$1"; cp -r "$here/src" "$here/package.blood" "$1/"
  sed -i '/args\[0\] == "play"/a\    if args.len() > 1 \&\& (args[0] == "programs" || args[0] == "instructions" || args[0] == "macros" || args[0] == "kicks" || args[0] == "load") { provide { std.Unsafe } { provide { Host, HostLinux, HostMac, HostFile, Code, Signals, CacheLinux, CacheMac } { return by_chance(args) } } }' "$1/src/main.blood"
  cp "$here/tests/vu/random.blood" "$1/src/by_chance.blood"
}
build() {
  source_to "$w/src"
  # A store of this checkout, or blood builds the source of another one and only warns.
  (cd "$w/src" && blood --db "${VU_STORE:-/tmp/bcsx2-vu-$(cksum <<< "$here" | cut -d' ' -f1)}" build -o "$1" > "$w/built" 2>&1) || { cat "$w/built"; exit 1; }
  if grep "belongs to workspace" "$w/built"; then echo "The store belongs to other source. Delete it, or name another with VU_STORE."; exit 1; fi
}
case ${1:-short} in
  build) build "$(realpath -m "$2")"; exit ;;
  source) source_to "$2"; exit ;;
  short) n=1 ;;
  arm64) n=0 ;;
  long) n=20 ;;
  *) sed -n 2,12p "$0"; exit 2 ;;
esac
most=100000
if [ $n = 0 ]; then
  # Under qemu everything takes far longer, so each part has a limit.
  most=20
  source_to "$w/src"; cp -r "$here/tools" "$w/src/"
  ARM_STORE="${VU_ARM_STORE:-/tmp/bcsx2-vu-arm-$(cksum <<< "$here" | cut -d' ' -f1)}" "$w/src/tools/build-arm64.sh" "$w/test"
else build "$w/test"; fi
seed=${SEED:-1000}
{
  grep -v '^#' "$here/tests/vu/seeds" | awk -v most="$most" '{print $1, $2, $3, most}'
  for i in $(seq "$(nproc)"); do echo "programs $((seed + i)) $((n ? 15000 * n : 300)) $most"; done
  for i in $(seq "$(nproc)"); do echo "macros $((seed + i)) $((n ? 30000 * n : 300)) $most"; done
  for i in $(seq "$(nproc)"); do echo "kicks $((seed + i)) $((n ? 2000 * n : 40)) $most"; done
  for i in $(seq "$(nproc)"); do echo "instructions $((seed + i)) $((n ? 2500 * n : 500)) $most"; done
} | xargs -P "$(nproc)" -L 1 "$w/test" > "$w/out" 2>&1 || { grep -A 60 WRONG "$w/out" | head -n 70; echo "The units differ from their interpreter."; exit 1; }
awk '/^programs/ {p += $4; b += $5} /^instructions/ {r += $4; d += $13; q += $15} /^macros/ {c += $4; v += $7} /^kicks/ {k += $7} END {print p, "programs with", b, "blocks,", r, "instructions,", d, "divisions and", q, "roots, and", c, "programs of the main processor with", v, "visits,", k, "packets with their way blocked: no difference"}' "$w/out"
