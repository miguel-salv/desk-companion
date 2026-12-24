#!/bin/sh
# Compiles one prototype for the real board and prints its size. Uploads nothing.
# Takes a minute or two, so run it in the background, and only one at a time.
set -e
lab=$(cd "$(dirname "$0")/.." && pwd)
name=${1:?which prototype?}
arduino-cli compile --fqbn "esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,CDCOnBoot=cdc" \
    --library "$lab/build/deps/lvgl-src" --build-path "$lab/build/board-$name" "$lab/$name/firmware/main" > "$lab/build/board-$name.log" 2>&1 \
    || { grep -n "error" "$lab/build/board-$name.log" | head -20; exit 1; }
grep "^Sketch uses\|^Global variables" "$lab/build/board-$name.log"
