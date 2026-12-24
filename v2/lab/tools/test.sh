#!/bin/sh
# Runs every test of one prototype, in four parts side by side.
#   v2/lab/tools/test.sh NAME        prints failures and a total. Not 0 if anything failed
#   v2/lab/tools/test.sh NAME-san    the build made with SANITIZE=1
lab=$(cd "$(dirname "$0")/.." && pwd)
bin="$lab/build/${1:?which prototype?}/clock_tests"
[ -x "$bin" ] || { echo "Build it first: tools/build.sh $1"; exit 2; }
out=$(mktemp -d)
for i in 0 1 2 3; do ( "$bin" --part $i 4 > "$out/$i" 2>&1; echo $? > "$out/$i.code" ) & done
wait
grep -hv "^ok \|tests passed" "$out"/[0-3]
awk '/tests passed/ { a += $1; b += $3 } END { print a " of " b " tests passed" }' "$out"/[0-3]
bad=$(cat "$out"/*.code | grep -vc '^0$')
rm -r "$out"
[ "$bad" = 0 ]
