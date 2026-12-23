#!/bin/bash
# Compares the sound chip with a model, sample by sample. usage: tests/iop/sound-models.sh BCSX2
# `make -C tests/iop` builds what it needs. The model comes from the same documents as the code, so it can't find a mistake in them.
cd "$(dirname "$0")/../.." || exit 1
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT; bad=0
for p in many-voices many-voices-ps2sdk effects; do
  timeout 60 "$1" --seconds 9 --wav "$w/$p.wav" "tests/iop/out/models/$p.elf" > "$w/$p" 2>/dev/null &
done; wait
for p in many-voices many-voices-ps2sdk effects; do
  echo "== $p"; grep '^ok\|^WRONG' "$w/$p"; ! grep -q '^WRONG' "$w/$p" || bad=1
  python3 "tests/iop/${p%-ps2sdk}.py" "$w/$p" "$w/$p.wav" tests/iop/out/parts/sample.bin || bad=1
done
exit $bad
