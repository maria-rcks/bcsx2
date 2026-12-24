#!/bin/bash
# The library without its window: made-up games, and what somebody does with them as lines on the input.
# usage: tests/library.sh BCSX2        a few seconds
set -eu
bcsx2=$(realpath "$1"); cd "$(dirname "$0")/.."
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
g=$w/games; s=$w/support; bad=0
python3 -I tests/mac/made-up-games.py "$g" 9 > "$w/said"
run() { printf '%s\n' "$@" | "$bcsx2" library --support "$s" > "$w/out"; }
has() { if grep -qF -- "$1" "$w/out"; then echo "ok $2"; else echo "WRONG $2"; cat "$w/out"; bad=1; fi; }
hasnt() { if grep -qF -- "$1" "$w/out"; then echo "WRONG $2"; cat "$w/out"; bad=1; else echo "ok $2"; fi; }
last() { tac "$w/out" | sed '/^show /q' | tac; }

run
has "show 0 " "an empty library is shown too"
run "path|$g" add
[ "$(last | wc -l)" = 9 ] && echo "ok a folder with nine games" || { echo "WRONG nine games"; cat "$w/out"; bad=1; }
has "|Paper Kites|$g/Paper Kites.iso|$g/Paper Kites.png|$s/covers/TEST-10000.png|0" "a name, a picture beside the disc and a place for one's own"
id=$(sed -n 's/^\(show [0-9]* \)\?\([0-9]*\)|Nine Bells|.*/\2/p' "$w/out" | tail -n 1)
run "start|$id"
has "play $id $g/Nine Bells.iso|Nine Bells" "a game starts"
run look
last | head -n 1 | grep -q "|Nine Bells|" && echo "ok the last played one is first" || { echo "WRONG order"; cat "$w/out"; bad=1; }
mkdir "$w/moved"; mv "$g/Nine Bells.iso" "$g/Tidebreaker.iso" "$w/moved/"
run "start|$id"
has "gone $id" "one that isn't there anymore says so"
hasnt "play $id" "and doesn't start"
run "locate|$id|$g/Paper Kites.iso"
has "tell 0 This is another game" "another disc isn't taken for it"
run "locate|$id|$w/moved/Nine Bells.iso"
last | grep -q '|1$' && { echo "WRONG something is still missing"; cat "$w/out"; bad=1; } || echo "ok it is found, and what moved with it too"
run "rename|$id|Ten Bells" "remove|1"
has "|Ten Bells|" "a new name"
[ "$(last | wc -l)" = 8 ] && [ -f "$g/Copper Canyon Rally.iso" ] && echo "ok taken out, and the file is still there" || { echo "WRONG removing"; bad=1; }
head -c 100000 /dev/zero > "$w/nothing.iso"
run "path|$w/nothing.iso" add
has "tell 0 This file isn’t a PlayStation 2 disc|" "a file that is no disc"
printf 'FILE "%s" BINARY\n' "Copper Canyon Rally.iso" > "$g/Kites on a String.cue"
run "path|$g/Kites on a String.cue" add
has "|Kites on a String|$g/Copper Canyon Rally.iso|" "a .cue leads to its file and names it"
# Whoever has 200 games waits for none of them.
python3 -I tests/mac/made-up-games.py "$w/many" 200 >> "$w/said"
run "path|$w/many" add
[ "$(last | wc -l)" = 209 ] || { echo "WRONG 200 more"; bad=1; }
t=$(date +%s%N); run look; t=$((($(date +%s%N) - t) / 1000000))
[ $t -lt 300 ] && echo "ok 209 games are there after $t ms" || { echo "WRONG 209 games took $t ms"; bad=1; }
[ $bad = 0 ] && echo "library: all right" || { echo "library: something is wrong"; exit 1; }
