#!/bin/bash
# Starts a game from the library on a Mac and comes back, without focus or sound, and with a library of its own.
# usage: try.sh BCSX2.app GAME.iso MADE-UP.iso       about 20 s. The last line is the result
set -u
app=$(cd "$1" && pwd)/Contents/MacOS/bcsx2; w=$(mktemp -d); trap 'rm -rf "$w"' EXIT; bad=0
try() { local s=$1; shift; perl -e 'alarm 30; exec @ARGV' "$app" library --support "$w/$s" "$@" > "$w/out" 2>&1; cat "$w/out"; }
has() { grep -q "$1" "$w/out" && echo "ok $2" || { echo "FAIL $2"; bad=1; }; }
echo "== a game starts, ends after 6 s, and the library is back"
try a --add "$2" --try play
has "ended with 0 .*was aside" "it ended by itself, and the library had made room"; has "the library is back" "the library is back"
[ "$(wc -c < "$w/a/card-1.ps2" 2>/dev/null | tr -d ' ')" = 8650752 ] && echo "ok the memory card is there" || { echo "FAIL no memory card"; bad=1; }
echo "== a disc without a program"
try b --add "$3" --try play
has "ended with 1" "it says that it can't be started"; has "can’t be started" "and so does the library"; has "the library is back" "the library is back"
echo "== somebody quits while a game runs"
try c --add "$2" --try quit
has "ended with 70 .*about to quit" "the game ended as it should first"
sleep 1; pgrep -f "$w" >/dev/null && { echo "FAIL something still runs"; pkill -f "$w"; bad=1; } || echo "ok nothing runs anymore"
[ $bad = 0 ] && echo "RESULT: all right" || { echo "RESULT: something is wrong"; exit 1; }
