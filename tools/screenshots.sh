#!/usr/bin/env bash
# Re-renders the README images in docs/img/ using the engine's capture mode
# (offscreen rendering, no visible window).
#
#   make screenshots      (or ./tools/screenshots.sh)
#
# Every shot uses seed 1234. Structure coordinates come from
#   ./build/worldmap --seed 1234 --size 3000

set -euo pipefail
cd "$(dirname "$0")/.."

BIN=./minecraft_voxel
OUT=docs/img
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$OUT"

shot() {   # shot <name> <engine arguments...>
    local name=$1; shift
    "$BIN" --seed 1234 --size 1600x900 "$@" --screenshot "$TMP/$name.png" > /dev/null
    sips -s format jpeg -s formatOptions 85 -Z 1280 "$TMP/$name.png" --out "$OUT/$name.jpg" > /dev/null
    echo "  $OUT/$name.jpg"
}

echo "Rendering screenshots..."
#                    target (x y z)       dist  height angle   time
shot landscape      --pos 0 75 0 --look 30 -22                     --time 0.12 --distance 12
shot village        --orbit   52 40  -54   40   28    45           --time 0.10 --distance 10
shot village_night  --orbit   52 38  -54   24   10   225           --time 0.82 --distance 8
shot temple         --orbit  169 44  -73   24   26   230           --time 0.10 --distance 8
shot pagoda         --orbit  -37 36 -146   26   10   120           --time 0.12 --distance 8
shot watchtower     --orbit  -35 66  156   34   26   210           --time 0.42 --distance 10
shot pyramid        --orbit -145 34 -615   36   14    60           --time 0.10 --distance 8
shot witch_hut      --orbit -159 33 -379   17   12   160           --time 0.10 --distance 8
shot lighthouse     --orbit -284 36   31   34    4   150           --time 0.47 --distance 10
shot castle         --orbit -414 64  925   42   22    45           --time 0.15 --distance 10
shot igloo          --orbit  729 33  378   16    8   200           --time 0.15 --distance 8
shot stone_circle   --orbit -477 42 -1200  24   16   240           --time 0.46 --distance 8
shot clouds         --pos 0 100 0 --look 20 4                      --time 0.15 --coverage 0.65 --distance 12
shot sunset         --pos 0 92 0 --look 14 8                       --time 0.48 --coverage 0.55 --distance 12
shot trees          --showcase --orbit 30 34 16 46 20 90           --time 0.13 --distance 6
shot blocks         --showcase --orbit 15 31 50 13 11 90           --time 0.13 --distance 5

echo "Rendering the biome map..."
./build/worldmap --seed 1234 --size 2400 --scale 3 --out "$TMP/map.png" > /dev/null
sips -s format jpeg -s formatOptions 88 "$TMP/map.png" --out "$OUT/map.jpg" > /dev/null
echo "  $OUT/map.jpg"
