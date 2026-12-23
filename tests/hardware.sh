#!/bin/bash
# Run the programs of ps2autotests and compare what they print with what a real console printed.
# usage: tests/hardware.sh BCSX2 [PATTERN]     KEEP=DIR keeps every output
# Like the script that recorded the console, it stops reading at the first "-- TEST END": a few programs
# return to the wrong place after it. Files of the second processor (.irx) run without a main program.
# Fetches the tests (ISC license) next to the build the first time. Runs them side by side.
set -u
exe=$(realpath "$1"); pattern=${2:-.}
tests=${PS2AUTOTESTS:-$HOME/tests/ps2autotests}
[ -d "$tests" ] || git clone -q --depth 1 https://github.com/unknownbrackets/ps2autotests "$tests" || exit 2
keep=${KEEP:-$(mktemp -d)}; mkdir -p "$keep"
one() {
  name=${1#"$2"/tests/}; name=${name%.*}; out="$3/${name//\//_}"
  timeout 6 "$4" --seconds ${SECONDS_EACH:-1} --log "$1" 2> "$out.log" | tr -d '\r' | sed '/^-- TEST END/q' > "$out.txt"
  tr -d '\r' < "${1%.*}.expected" > "$out.want"
  total=$(wc -l < "$out.want")
  wrong=$(diff "$out.want" "$out.txt" | grep -c '^<')
  extra=$(diff "$out.want" "$out.txt" | grep -c '^>')
  if [ "$wrong" = 0 ] && [ "$extra" = 0 ]; then echo "ok   $name ($total lines)"
  else echo "FAIL $name: $wrong of $total lines wrong"; fi
}
export -f one
find "$tests/tests" -name '*.elf' -o -name '*.irx' | grep -E "$pattern" | sort | while read -r f; do [ -f "${f%.*}.expected" ] && echo "$f"; done |
  xargs -P "$(nproc)" -I{} bash -c 'one "$@"' _ {} "$tests" "$keep" "$exe" | sort > "$keep/summary"
cat "$keep/summary"
echo "$(grep -c '^ok' "$keep/summary") of $(wc -l < "$keep/summary") programs print exactly what the console did"
! grep -q '^FAIL' "$keep/summary"
