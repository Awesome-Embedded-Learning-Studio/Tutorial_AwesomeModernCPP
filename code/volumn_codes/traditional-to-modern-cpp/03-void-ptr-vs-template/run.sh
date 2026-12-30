#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/pointers-24.XXXXXXXX)
trap 'case "$work" in /tmp/pointers-24.????????) rm -rf -- "$work" ;; esac' EXIT
trap 'exit 1' HUP INT TERM

gcc -std=c17 -O0 -Wall -Wextra "$DIR/bytes.c" -o "$work/c"
g++ -std=c++17 -O0 -Wall -Wextra "$DIR/typed.cpp" -o "$work/cpp"
"$work/c"
"$work/cpp"

for test in MIXED; do
    if g++ -std=c++17 -D"$test" -fsyntax-only "$DIR/typed.cpp" 2>"$work/diag"; then
        echo "$test: expected a compile error" >&2
        exit 1
    fi
    echo "$test: rejected"
    grep -E 'error:|note:.*conflicting' "$work/diag" | head -3
done
