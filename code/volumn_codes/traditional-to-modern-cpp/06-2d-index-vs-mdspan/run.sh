#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/pointers-27.XXXXXXXX)
trap 'case "$work" in /tmp/pointers-27.????????) rm -rf -- "$work" ;; esac' EXIT
trap 'exit 1' HUP INT TERM

gcc -std=c17 -O0 -Wall -Wextra "$DIR/grid.c" -o "$work/c"
g++ -std=c++23 -O0 -Wall -Wextra "$DIR/grid.cpp" -o "$work/cpp"
"$work/c"
"$work/cpp"

for test in ONE_INDEX; do
    if g++ -std=c++23 -D"$test" -fsyntax-only "$DIR/grid.cpp" 2>"$work/diag"; then
        echo "$test: expected a compile error" >&2
        exit 1
    fi
    echo "$test: rejected"
    grep -m 1 'error:' "$work/diag"
done
