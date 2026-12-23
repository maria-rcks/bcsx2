#!/bin/bash
# Play a free game from its disc into its first level, and say where the time of each picture goes.
# usage: bench/game.sh BCSX2
# The game is SuperTux for the PS2 (GPL-2.0). It is fetched once into ~/games and isn't part of this
# repository. Medians in milliseconds, and in brackets what 99 of 100 pictures stay under.
set -eu
exe=$(realpath "$1"); d=$HOME/games/st; mkdir -p "$d"; cd "$d"
[ -f supertux.iso ] || {
  curl -fsSL -o st.zip https://github.com/headshot2017/supertux-ps2/releases/download/v0.1.1a/supertux-ps2-cd.zip
  echo "27829aaf15efc44744c9e55b758407f4d96386d2707659e2995e821aa04da9e0  st.zip" | sha256sum -c --quiet
  python3 -I -m zipfile -e st.zip .
}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
"$exe" --press 1500:64 --press 1506:0 --press 1600:16384 --press 1606:0 --press 1680:16384 --press 1686:0 \
  --press 4900:64 --press 4920:0 --press 5000:16384 --press 5006:0 --seconds 90 --log --times-to "$w/t" ${PNG:+--png "$PNG"} \
  --disc supertux.iso > "$w/log" 2>&1 || true
grep "thousand instr" "$w/log"
python3 -I - "$w/t" <<'P'
import sys
rows=[list(map(int,l.split())) for l in open(sys.argv[1])]
names=["whole","main processor","vector units","graphics","second processor","sound"]
print("%-6s"%"", *["%-18s"%n for n in names], "over 16.7 ms", sep=" | ")
for title,a,b in ("title",900,1490),("map",4300,4890),("level",5060,9999):
    r=[x for x in rows if a<x[0]<=b]; out=[]
    for k in range(6):
        v=sorted(x[k+1] for x in r); out.append("%5.2f (%5.2f)     "%(v[len(v)//2]/1000,v[len(v)*99//100]/1000))
    print("%-6s"%title, *out, "%d of %d"%(sum(x[1]>16683 for x in r),len(r)), sep=" | ")
P
