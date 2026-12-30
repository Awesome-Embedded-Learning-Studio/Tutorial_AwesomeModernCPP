#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/pointers-31.XXXXXXXX)
trap 'case "$work" in /tmp/pointers-31.????????) rm -rf -- "$work" ;; esac' EXIT
trap 'exit 1' HUP INT TERM

gcc -std=c17 -O0 -Wall -Wextra "$DIR/buffer.c" -o "$work/c"
g++ -std=c++20 -O0 -Wall -Wextra "$DIR/string.cpp" -o "$work/cpp"
"$work/c"
"$work/cpp"

g++ -std=c++20 -DNO_CONSTRUCTION -fsyntax-only "$DIR/string.cpp"
echo 'NO_CONSTRUCTION: accepted (not executed)'
if g++ -std=c++20 -g -O0 -no-pie -fsanitize=leak "$DIR/string.cpp" -o "$work/clean"; then
    "$work/clean"
    g++ -std=c++20 -g -O0 -no-pie -fsanitize=leak -DNO_DESTRUCTION \
        "$DIR/string.cpp" -o "$work/leak"
    status=0
    LSAN_OPTIONS=exitcode=23 "$work/leak" 2>"$work/diag" || status=$?
    if [ "$status" != 23 ] || ! grep -q 'Direct leak' "$work/diag"; then
        head -20 "$work/diag" >&2
        exit 1
    fi
    grep -E 'Direct leak|SUMMARY:' "$work/diag"
else
    echo 'LeakSanitizer unavailable, skipping optional test'
fi
