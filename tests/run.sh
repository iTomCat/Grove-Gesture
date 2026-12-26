#!/bin/sh
# Testy na komputerze z nagłówkami lokalnych bibliotek PlatformIO.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -f "$tmp/Arduino.h" "$tmp/Wire.h" "$tmp/filtr" "$tmp/jasnosc"; rmdir "$tmp"' EXIT
printf '#include <stdint.h>\n#define PI 3.14159265358979323846\n' > "$tmp/Arduino.h"
printf 'class TwoWire;\n' > "$tmp/Wire.h"
c++ -std=c++11 -Wall -Wextra -I"$tmp" -Isrc -I".pio/libdeps/nodemcu-32s/RevEng PAJ7620/src" \
    tests/filtr.cpp -o "$tmp/filtr"
"$tmp/filtr"
c++ -std=c++11 -Wall -Wextra -Isrc -I".pio/libdeps/nodemcu-32s/Adafruit NeoPixel" \
    tests/jasnosc.cpp -o "$tmp/jasnosc"
"$tmp/jasnosc"
