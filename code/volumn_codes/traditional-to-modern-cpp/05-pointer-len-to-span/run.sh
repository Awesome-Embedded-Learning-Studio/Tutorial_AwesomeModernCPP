#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/pointers-26.XXXXXXXX)
trap 'case "$work" in /tmp/pointers-26.????????) rm -rf -- "$work" ;; esac' EXIT
trap 'exit 1' HUP INT TERM

gcc -std=c17 -O0 -Wall -Wextra "$DIR/sum.c" -o "$work/c"
g++ -std=c++20 -O0 -Wall -Wextra "$DIR/view.cpp" -o "$work/cpp"
"$work/c"
"$work/cpp"
g++ -std=c++20 -DBAD_INDEX -fsyntax-only "$DIR/view.cpp"
echo 'BAD_INDEX: accepted (not executed)'

for test in CHECK_AT; do
    if g++ -std=c++20 -D"$test" -fsyntax-only "$DIR/view.cpp" 2>"$work/diag"; then
        echo "$test: expected a compile error" >&2
        exit 1
    fi
    echo "$test: rejected"
    grep -E 'error:|note:.*conflicting' "$work/diag" | head -3
done

if g++ -std=c++26 -DCHECK_AT -fsyntax-only "$DIR/view.cpp" 2>"$work/probe"; then
    echo 'C++26:'
    g++ -std=c++26 -DCHECK_AT -O0 -Wall -Wextra "$DIR/view.cpp" -o "$work/checked"
    "$work/checked"
else
    echo 'C++26 span::at unavailable, skipping optional test'
    head -3 "$work/probe"
fi
