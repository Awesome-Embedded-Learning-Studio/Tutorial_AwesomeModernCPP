#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/pointers-30.XXXXXXXX)
trap 'case "$work" in /tmp/pointers-30.????????) rm -rf -- "$work" ;; esac' EXIT
trap 'exit 1' HUP INT TERM

gcc -std=c17 -O0 -Wall -Wextra "$DIR/octets.c" -o "$work/c"
g++ -std=c++17 -O0 -Wall -Wextra "$DIR/octets.cpp" -o "$work/cpp"
"$work/c"
"$work/cpp"

for test in ADD STREAM MIXED_ORDER; do
    if g++ -std=c++17 -D"$test" -fsyntax-only "$DIR/octets.cpp" 2>"$work/diag"; then
        echo "$test: expected a compile error" >&2
        exit 1
    fi
    echo "$test: rejected"
    grep -m 1 'error:' "$work/diag"
done
