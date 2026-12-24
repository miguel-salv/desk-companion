#!/bin/sh
# Builds one prototype: its simulator and its tests.
#   v2/lab/tools/build.sh NAME          into v2/lab/build/NAME
#   SANITIZE=1 v2/lab/tools/build.sh NAME   the same, but stops at the first memory mistake, into build/NAME-san
set -e
lab=$(cd "$(dirname "$0")/.." && pwd)
name=${1:?which prototype?}
deps="$lab/build/deps"
theirs="$lab/../sim/build/_deps"   # what the normal simulator build downloaded. Only read
get() {  # folder, address, version
    [ -d "$deps/$1" ] && return
    [ -d "$theirs/$1" ] && { mkdir -p "$deps"; ln -s "$theirs/$1" "$deps/$1"; return; }
    git clone -q --depth 1 -b "$3" "$2" "$deps/$1"
}
get lvgl-src https://github.com/lvgl/lvgl.git v8.4.0
get arduinojson-src https://github.com/bblanchon/ArduinoJson.git v7.4.3
lib="$deps/liblvgl.a"
if [ ! -f "$lib" ]; then
    mkdir -p "$deps/lvgl"
    cmake -G Ninja -S "$lab/tools/lvgl" -B "$deps/lvgl" -DLVGL_SRC="$deps/lvgl-src" -DCONF="$lab/_base/sim" >/dev/null
    cmake --build "$deps/lvgl"
    cp "$deps/lvgl/liblvgl.a" "$lib"
fi
out="$lab/build/$name${SANITIZE:+-san}"
[ -f "$out/build.ninja" ] || cmake -G Ninja -S "$lab/$name/sim" -B "$out" -DLVGL_LIB="$lib" -DLVGL_SRC="$deps/lvgl-src" \
    -DJSON_SRC="$deps/arduinojson-src" -DSANITIZE="${SANITIZE:+ON}" >/dev/null
nice cmake --build "$out" -j "${JOBS:-3}"
