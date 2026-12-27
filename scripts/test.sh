#!/bin/sh
# Host-side tests for the Wi-Fi screenshot subsystem.
# Firmware compilation is a separate gate: ./scripts/build.sh
set -e
cd "$(dirname "$0")/.."
CC="${CC:-gcc}"
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
"$CC" -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -g \
    -Isrc -Isrc/wifi \
    tests/wifi/test_wifi.c \
    src/wifi/wifi_config.c src/wifi/wifi_backend_none.c \
    src/wifi/wifi_screenshot.c src/wifi/wifi_http.c src/lodepng.c \
    -lm -o "$OUT/test_wifi"
(cd "$OUT" && ./test_wifi)
python3 tests/wifi/verify_png.py "$OUT"
echo "test.sh: PASS"
