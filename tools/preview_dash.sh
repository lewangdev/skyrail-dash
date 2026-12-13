#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
sources=(main/game.c main/sfx.c main/cues.c main/paint.c components/bsp/src/bsp_display_rounding.c)
flags=(-std=c11 -O2 -Wall -Wextra -Werror -Imain -Icomponents/bsp/src)
"${CC:-cc}" "${flags[@]}" -fsanitize=address,undefined -fno-sanitize-recover=all tests/test_paint.c "${sources[@]}" -o build/check_paint
build/check_paint --stress
"${CC:-cc}" "${flags[@]}" tools/preview_dash.c "${sources[@]}" -o build/dash
raw="$(mktemp build/dash.raw.XXXXXX)"
trap 'rm -f "$raw" "$raw.pcm"' EXIT
build/dash 840 "$raw.pcm" > "$raw" 2>build/frames.log
input=(-loglevel error -y -f rawvideo -pix_fmt rgb565be -s 240x320 -r 40 -i "$raw")
ffmpeg "${input[@]}" -f s16le -ar 16000 -ac 1 -i "$raw.pcm" -c:a aac -b:a 64k -ar 48000 -vf 'scale=720:960:flags=neighbor,format=yuv420p' -c:v libx264 -crf 11 -movflags +faststart build/skyrail-dash.mp4
ffmpeg "${input[@]}" -vf "select='eq(n,15)+eq(n,90)+eq(n,181)+eq(n,223)+eq(n,272)+eq(n,352)+eq(n,381)+eq(n,510)+eq(n,796)',tile=3x3,scale=1080:1440:flags=neighbor" -frames:v 1 build/contact.png
ffmpeg "${input[@]}" -filter_complex 'trim=end_frame=408,fps=20,scale=480:640:flags=neighbor,split[preview][pal];[pal]palettegen=stats_mode=full[p];[preview][p]paletteuse=dither=none' -loop 0 build/skyrail-dash.gif
"${CC:-cc}" "${flags[@]}" tools/preview_sfx.c main/sfx.c -o build/preview_sfx
build/preview_sfx | ffmpeg -loglevel error -y -f s16le -ar 16000 -ac 1 -i pipe:0 -c:a pcm_s16le build/skyrail-sounds.wav
