#!/bin/bash
# Draws the library's window into pictures, on a Mac: nothing comes onto the screen, takes the keyboard or touches the
# owner's library. usage: look.sh BCSX2.app FEW MANY OUT       half a minute
# FEW and MANY are folders of games that don't exist (made-up-games.py).
set -eu
app=$(cd "$1" && pwd)/Contents/MacOS/bcsx2; few=$(cd "$2" && pwd); many=$(cd "$3" && pwd); mkdir -p "$4"; out=$(cd "$4" && pwd)
w=$(mktemp -d "$out/support.XXXX"); trap 'rm -rf "$w"' EXIT
bad=0
# look NAME SUPPORT ARGUMENTS...
look() { local n=$1 s=$2; shift 2; rm -f "$out/$n.png"; perl -e 'alarm 25; exec @ARGV' "$app" library --support "$w/$s" --png "$out/$n.png" "$@" || true; [ -s "$out/$n.png" ] || { echo "FAIL no picture $n"; bad=1; }; }
look empty-light empty --light
look empty-dark empty --dark
look light few --add "$few" --light
look dark few --dark
look narrow few --light --size 460x620
mkdir "$w/games"; cp "$few"/* "$w/games/"
look before-missing gone --add "$w/games" --light
rm "$w/games/Harbor Lights.iso" "$w/games/The Last Orchard.iso"
look missing-light gone --light
look missing-dark gone --dark
rm "$out/before-missing.png"
look many-first many --add "$many" --light --size 1240x800
look many-again many --dark --size 1240x800
[ $bad = 0 ] && echo "RESULT: all pictures are in $out" || { echo "RESULT: pictures are missing"; exit 1; }
