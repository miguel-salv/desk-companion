#!/bin/sh
# Opens two linked clocks and the relay between them. Closing both stops the relay.
#   ./sim/pair.sh             add --trouble to lose, repeat and shuffle messages
set -e
cd "$(dirname "$0")/build"
[ -s pair-code.txt ] || ./clock_sim --make-code > pair-code.txt
code=$(cat pair-code.txt)

python3 ../../relay/relay.py --mail relay-mail.db "$@" &
relay=$!
trap 'kill $relay 2>/dev/null || true' EXIT
trap 'exit 1' INT TERM
sleep 0.5
kill -0 $relay 2>/dev/null || exit 1

./clock_sim --clock a --pair "$code" &
a=$!
./clock_sim --clock b --pair "$code" &
b=$!
wait $a || true
wait $b || true
