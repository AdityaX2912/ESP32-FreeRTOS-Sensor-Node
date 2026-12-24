#!/usr/bin/env bash
# Builds an Arduino-IDE / arduino-cli sketch folder from this PlatformIO
# layout, so the same code builds with either tool.
#   tools/make_sketch.sh build/esp32node
#   arduino-cli compile -b esp32:esp32:esp32 build/esp32node
set -euo pipefail
out=${1:-build/esp32node}
root=$(cd "$(dirname "$0")/.." && pwd)
rm -rf "$out" && mkdir -p "$out"
cp "$root"/src/*.cpp "$root"/include/*.h "$root"/lib/*/*.h "$root"/lib/*/*.cpp "$out"/
if [ -f "$root/include/config.h" ]; then
  cp "$root/include/config.h" "$out/config.h"
else
  cp "$root/include/config.example.h" "$out/config.h"
fi
echo "// Code lives in main.cpp; this file only names the sketch." > "$out/$(basename "$out").ino"
echo "Sketch ready in $out"
