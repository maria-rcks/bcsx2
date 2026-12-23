#!/bin/bash
# Play a free game from its disc into its first level, and say where the time of each picture goes.
# usage: bench/game.sh BCSX2          HOW=--background plays it at its own speed, in a window
# The game is SuperTux for the PS2 (GPL-2.0). It is fetched once into ~/games and isn't part of this
# repository. Medians in milliseconds, and in brackets what 99 of 100 pictures stay under.
set -eu
exe=$(realpath "$1"); d=$HOME/games/st; mkdir -p "$d"; cd "$d"
[ -f supertux.iso ] || {
  curl -fsSL -o st.zip https://github.com/headshot2017/supertux-ps2/releases/download/v0.1.1a/supertux-ps2-cd.zip
  echo "27829aaf15efc44744c9e55b758407f4d96386d2707659e2995e821aa04da9e0  st.zip" | sha256sum -c --quiet
  python3 -I -m zipfile -e st.zip .
}
"$exe" --press 1500:64 --press 1506:0 --press 1600:16384 --press 1606:0 --press 1680:16384 --press 1686:0 \
  --press 4900:64 --press 4920:0 --press 5000:16384 --press 5006:0 --seconds "${SECONDS_LONG:-90}" --log ${PNG:+--png "$PNG"} ${HOW:-} \
  --part title:901:1490 --part map:4301:4890 --part level:5061:9999 --disc supertux.iso 2>&1 | grep -E "^(ms,|title|map|level)|thousand instr|pictures in"
