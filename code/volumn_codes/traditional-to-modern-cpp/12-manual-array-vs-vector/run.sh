#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/pointers-33.XXXXXXXX)
trap 'case "$work" in /tmp/pointers-33.????????) rm -rf -- "$work" ;; esac' EXIT
trap 'exit 1' HUP INT TERM

gcc -std=c17 -O0 -Wall -Wextra "$DIR/array.c" -o "$work/c"
g++ -std=c++17 -O0 -Wall -Wextra "$DIR/vector.cpp" -o "$work/cpp"
"$work/c"
"$work/cpp"
