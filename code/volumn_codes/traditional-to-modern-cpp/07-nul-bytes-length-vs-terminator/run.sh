#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/pointers-28.XXXXXXXX)
trap 'case "$work" in /tmp/pointers-28.????????) rm -rf -- "$work" ;; esac' EXIT
trap 'exit 1' HUP INT TERM

gcc -std=c17 -O0 -Wall -Wextra "$DIR/packet.c" -o "$work/c"
g++ -std=c++17 -O0 -Wall -Wextra "$DIR/packet.cpp" -o "$work/cpp"
printf 'ab\000cd' > "$work/input"
"$work/c" < "$work/input"
"$work/cpp" < "$work/input"
