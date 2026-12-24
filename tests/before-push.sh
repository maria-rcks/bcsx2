#!/bin/bash
# Everything that has to be right before a change goes to `main`, on x86-64 and on arm64 (under qemu).
# usage: tests/before-push.sh           about four minutes on 4 cores
#        tests/before-push.sh source    only names the source as it is now, by a checksum
# When all of it passes, out/before-push says for which source and commit. tools/build-mac.sh looks
# there and makes no package from any other source.
# Needs Blood 0.0.22, clang, lld, git, and for arm64 qemu-user, gcc-aarch64-linux-gnu and
# libc6-dev-arm64-cross (the names of Debian and Ubuntu).
# Besides ps2autotests, which is fetched, it compares the programs of ps2sdk's samples in SAMPLES (or
# ~/samples) and bench/*.elf, as far as they are there.
set -u
cd "$(dirname "$0")/.."
source_now() { { echo package.blood; find src -type f; } | LC_ALL=C sort | xargs sha256sum | sha256sum | cut -c1-16; }
[ "${1:-}" != source ] || { source_now; exit; }
for x in blood clang ld.lld qemu-aarch64 aarch64-linux-gnu-gcc; do command -v $x >/dev/null || { echo "NOT PASSED: $x is missing, see the top of this script"; exit 1; }; done
# Without our own programs everything else can still pass, so they have to be there: all that the Makefiles name.
for t in tests/kernel tests/iop tests/vu/programs; do make -q -C $t >/dev/null 2>&1 || { echo "NOT PASSED: the programs of $t aren't built, or are older than their source. \`make -C $t\` builds them, see docs/parts.md"; exit 1; }; done
begun=$(source_now); mkdir -p out; rm -f out/before-push
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
tests=${PS2AUTOTESTS:-$HOME/tests/ps2autotests}; samples=${SAMPLES:-$HOME/samples}
elfs() { find "$@" -name '*.elf' 2>/dev/null | sort; }

tests/mac/check.sh || { echo "NOT PASSED: the Mac's part is wrong"; exit 1; }
blood build -o "$w/x64" > "$w/x64.log" 2>&1 || { cat "$w/x64.log"; echo "NOT PASSED: it doesn't build"; exit 1; }
# A store that another version of Blood has used can make it refuse the standard library.
blood --db "$w/library-store" test src/app/library.blood > "$w/library.log" 2>&1 && tests/library.sh "$w/x64" >> "$w/library.log" 2>&1 || { cat "$w/library.log"; echo "NOT PASSED: the library is wrong"; exit 1; }
# These two are known. Everything else is new.
cat > "$w/known" <<'END'
FAIL cpu/ee_fpu/branchdelay: 1 of 4 lines wrong
FAIL vu/lower/efu: 3 of 223 lines wrong
END
x64() {
  tests/hardware.sh "$w/x64" > "$w/hardware"
  tail -n 1 "$w/hardware"
  grep -c '^ok' "$w/hardware" | grep -qv '^0$' && diff <(grep '^FAIL' "$w/hardware") "$w/known" || return 1
  # Our own programs say themselves what is wrong. `make -C` with tests/kernel, tests/iop and tests/vu/programs builds
  # them, with ps2dev.
  for p in $(elfs tests/kernel tests/vu/programs) $(find tests/iop/out -maxdepth 1 -type f 2>/dev/null | sort); do
    timeout 60 "$w/x64" --seconds 15 --card "$w/card" $([[ $p != *.iso ]] || echo --disc) "$p" > "$w/own" 2>/dev/null; echo "$(basename "$p"): $(grep -c '^ok' "$w/own") right"
    grep '^WRONG' "$w/own" && return 1; grep -q '^done' "$w/own" || { echo "$p didn't come to its end"; return 1; }
  done
  tests/iop/sound-models.sh "$w/x64" || return 1
  mapfile -t all < <(elfs "$tests/tests" "$samples" bench tests/kernel tests/iop tests/vu/programs)
  tests/compare.sh "$w/x64" "${all[@]}"
}
arm64() {
  tools/build-arm64.sh "$w/arm64" || return 1
  t=$tests/tests/cpu
  mapfile -t some < <(elfs "$t/ee" "$t/ee_fpu" "$t/ee_simd" "$tests/tests/dma/spr" "$samples/graph" "$samples/draw/cube" bench)
  tests/compare.sh "$w/arm64" "${some[@]}"
}
bad=0
# Both halves share the cores. The tests are there once the first one has begun.
[ -d "$tests" ] || tests/hardware.sh "$w/x64" '^$' >/dev/null
x64 > "$w/1" 2>&1 & one=$!
arm64 > "$w/2" 2>&1 & two=$!
wait $one || bad=1; echo "== x86-64"; cat "$w/1"
wait $two || bad=1; echo "== arm64"; cat "$w/2"
for how in short arm64; do echo "== vector units, $how"; tests/vu/run.sh $how || bad=1; done

[ "$begun" = "$(source_now)" ] || { echo "NOT PASSED: the source changed meanwhile"; exit 1; }
[ $bad = 0 ] || { echo "NOT PASSED"; exit 1; }
commit=${COMMIT:-$(git rev-parse --short HEAD 2>/dev/null || echo unknown)}
printf 'source %s\ncommit %s\n' "$begun" "$commit" > out/before-push
echo "PASSED: source $begun, commit $commit"
