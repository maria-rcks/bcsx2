#!/bin/bash
# Run programs in translated code and in the interpreter side by side and compare every register.
# usage: tests/compare.sh BCSX2 FILE.elf...      SECONDS_EACH=N for longer runs
# After 25 s (WITHIN=MS) a program counts with what it did until then: "same" says how much that was.
set -u
exe=$(realpath "$1"); shift
one() {
  r=$(timeout 60 "$1" --seconds "${SECONDS_EACH:-1}" --within "${WITHIN:-25000}" --compare "$2" 2>&1 >/dev/null | tail -n 1)
  case $r in same*) echo "ok   $2: ${r#same: }" ;; *) echo "FAIL $2: ${r:-no answer}" ;; esac
}
export -f one
out=$(printf '%s\n' "$@" | xargs -P "$(nproc)" -I{} bash -c 'one "$@"' _ "$exe" {} | sort)
grep FAIL <<< "$out"
echo "$(grep -c '^ok' <<< "$out") of $# programs do the same in translated code"
! grep -q FAIL <<< "$out"
