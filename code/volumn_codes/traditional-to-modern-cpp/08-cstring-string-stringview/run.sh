#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/pointers-29.XXXXXXXX)
trap 'case "$work" in /tmp/pointers-29.????????) rm -rf -- "$work" ;; esac' EXIT
trap 'exit 1' HUP INT TERM

gcc -std=c17 -O0 -Wall -Wextra "$DIR/text.c" -o "$work/c"
g++ -std=c++17 -O0 -Wall -Wextra "$DIR/text.cpp" -o "$work/cpp"
"$work/c"
"$work/cpp"

if command -v clang++ >/dev/null 2>&1; then
    clang++ -std=c++17 -DDANGLING -Wdangling-gsl -fsyntax-only "$DIR/text.cpp"
else
    echo 'Optional clang++ lifetime diagnostic unavailable'
fi
