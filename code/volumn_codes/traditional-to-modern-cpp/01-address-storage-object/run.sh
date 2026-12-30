#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/pointers-22.XXXXXXXX)
trap 'case "$work" in /tmp/pointers-22.????????) rm -rf -- "$work" ;; esac' EXIT
trap 'exit 1' HUP INT TERM

gcc -std=c17 -O0 -Wall -Wextra "$DIR/storage.c" -o "$work/c"
g++ -std=c++20 -O0 -Wall -Wextra "$DIR/lifetime.cpp" -o "$work/cpp"
"$work/c"
"$work/cpp"
g++ -std=c++20 -DDEAD_RUNTIME -fsyntax-only "$DIR/lifetime.cpp"
echo 'DEAD_RUNTIME: accepted (not executed)'

for test in DEAD_CONSTANT; do
    if g++ -std=c++20 -D"$test" -fsyntax-only "$DIR/lifetime.cpp" 2>"$work/diag"; then
        echo "$test: expected a compile error" >&2
        exit 1
    fi
    echo "$test: rejected"
    grep -E 'error:|note:.*conflicting' "$work/diag" | head -3
done
