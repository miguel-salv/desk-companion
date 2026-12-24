#!/bin/sh
# Two linked clocks of one prototype, with their own relay.
#   tools/duo.sh NAME                          in two windows, to play with
#   tools/duo.sh NAME "script a" "script b"    without windows, side by side in real time
#   TROUBLE=1 loses, repeats and shuffles messages. KEEP=folder keeps what they saved between runs
set -e
lab=$(cd "$(dirname "$0")/.." && pwd)
sim="$lab/build/${1:?which prototype?}/clock_sim"
dir=${KEEP:-$(mktemp -d)}
mkdir -p "$dir"
port=$(python3 -c "import socket; s = socket.socket(); s.bind(('127.0.0.1', 0)); print(s.getsockname()[1])")
[ -s "$dir/code" ] || (umask 077; "$sim" --make-code > "$dir/code")   # never print this
python3 "$lab/$1/relay/relay.py" --port "$port" --mail "$dir/mail.db" ${TROUBLE:+--trouble} > "$dir/relay.log" 2>&1 &
relay=$!
finish() { kill $relay 2>/dev/null || true; wait $relay 2>/dev/null || true; [ -n "$KEEP" ] || rm -rf "$dir"; }
trap finish EXIT
trap 'exit 1' INT TERM
sleep 0.4
code=$(cat "$dir/code")
clock() {  # which, script
    if [ -n "$2" ]; then "$sim" --clock "$1" --pair "$code" --relay "127.0.0.1:$port" --saved "$dir/$1.txt" --realtime --script "$2" 2>&1 | sed "s/^/$1 /"
    else "$sim" --clock "$1" --pair "$code" --relay "127.0.0.1:$port" --saved "$dir/$1.txt"; fi
}
clock a "$2" & a=$!
clock b "$3" & b=$!
wait $a || true
wait $b || true
