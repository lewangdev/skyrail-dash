#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp="$(mktemp -d "${TMPDIR:-/tmp}/passport-motion.XXXXXX")"
cleanup() {
    for exe in "$tmp/bsp" "$tmp/tilt" "$tmp/link"; do
        if [[ -f "$exe" ]]; then unlink "$exe"; fi
    done
    rmdir "$tmp"
}
trap cleanup EXIT

flags=(-std=c11 -Wall -Wextra -Werror)
"${CC:-cc}" "${flags[@]}" -Itests/motion -Itests/battery_stubs -Itests/bsp_stubs \
    -Imain -Icomponents/bsp/include tests/motion/test_bsp_motion.c components/bsp/src/bsp_motion.c main/tilt.c \
    -o "$tmp/bsp"
"$tmp/bsp"

"${CC:-cc}" "${flags[@]}" -Imain tests/motion/test_tilt.c main/tilt.c \
    -lm -o "$tmp/tilt"
"$tmp/tilt"

"${CC:-cc}" "${flags[@]}" -Imain tests/motion/test_link.c main/tilt.c -o "$tmp/link"
"$tmp/link"
