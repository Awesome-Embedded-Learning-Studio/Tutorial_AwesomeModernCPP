#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/pointers-34.XXXXXXXX)
trap 'case "$work" in /tmp/pointers-34.????????) rm -rf -- "$work" ;; esac' EXIT
trap 'exit 1' HUP INT TERM

gcc -std=c17 -O0 -Wall -Wextra "$DIR/context.c" -o "$work/c"
g++ -std=c++17 -O0 -Wall -Wextra "$DIR/closure.cpp" -o "$work/cpp"
"$work/c"
"$work/cpp"
if g++ -std=c++17 -DTO_POINTER -fsyntax-only "$DIR/closure.cpp" 2>"$work/diag"; then
    echo 'Expected conversion to fail' >&2
    exit 1
fi
grep -m 1 'error:' "$work/diag"
