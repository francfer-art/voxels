#!/usr/bin/env bash
# Regenerates the README videos in docs/videos/ (MP4) and their GIF previews in
# docs/img/ using the engine's offscreen recording mode. Requires ffmpeg.
#
#   make videos      (or ./tools/videos.sh)
#
# Every clip uses seed 1234; structure coordinates come from
#   ./build/worldmap --seed 1234 --size 3000

set -euo pipefail
cd "$(dirname "$0")/.."

BIN=./minecraft_voxel
VID=docs/videos
GIF=docs/img
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$VID" "$GIF"

clip() {   # clip <name> <gif seconds> <gif speed-up> <engine arguments...>
    local name=$1 secs=$2 speed=$3; shift 3
    "$BIN" --seed 1234 --size 1280x720 --fps 30 "$@" --video "$TMP/$name.mp4" | tail -1
    ffmpeg -loglevel error -y -i "$TMP/$name.mp4" -c:v libx264 -preset slow -crf 27 \
        -pix_fmt yuv420p -movflags +faststart "$VID/$name.mp4"
    # GIF preview: 480 px wide, 12 fps, optimised palette
    ffmpeg -loglevel error -y -i "$TMP/$name.mp4" -vf \
        "setpts=PTS/$speed,fps=12,scale=480:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=96:stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=5:diff_mode=rectangle" \
        -t "$secs" "$GIF/$name.gif"
    echo "  $VID/$name.mp4 ($(du -h "$VID/$name.mp4" | cut -f1)), $GIF/$name.gif ($(du -h "$GIF/$name.gif" | cut -f1))"
}

echo "Recording clips..."
#                    gif s  x   target (x y z)   dist height angle
clip village          6     1   --orbit   52 40  -54   46   24    20  --anim orbit --speed 14 --frames 300 --time 0.09 --distance 10
clip flyover          6     1   --pos 40 80 -20 --look 35 -14         --anim fly   --speed 18 --frames 360 --time 0.12 --distance 12
clip timelapse        6     2.5 --orbit   52 38  -54   60   30   200  --anim timelapse --speed 1 --frames 450 --time 0.0 --coverage 0.5 --distance 10
clip castle           6     1   --orbit -414 64  925   48   26     0  --anim orbit --speed 14 --frames 300 --time 0.44 --distance 10
