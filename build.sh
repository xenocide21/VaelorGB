#!/bin/sh
# Builds Vaelor GB (Game Boy Color only, MBC5 + battery save)
set -e
cd "$(dirname "$0")"
GBDK=${GBDK:-$HOME/gbdk}   # path to GBDK-2020 4.3.0
mkdir -p build && rm -f build/*.o
python3 tools/assets.py
for f in assets assets_b2 gfx core combat game dungeon save; do
  $GBDK/bin/lcc $EXTRA -Wa-l -Wf--opt-code-speed -c -o build/$f.o src/$f.c
done
$GBDK/bin/lcc -Wm-yC -Wm-yn"VAELOR GB" -Wl-yt0x1B -Wl-ya1 -Wl-yo8 -Wl-m -Wl-j -o build/${OUT:-vaelor}.gbc build/*.o
$GBDK/bin/romusage build/vaelor.map -g 2>/dev/null | tail -12 || true
