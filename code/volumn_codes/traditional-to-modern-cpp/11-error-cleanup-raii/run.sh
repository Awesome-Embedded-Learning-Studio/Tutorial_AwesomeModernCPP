#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/pointers-32.XXXXXXXX)
trap 'case "$work" in /tmp/pointers-32.????????) rm -rf -- "$work" ;; esac' EXIT
trap 'exit 1' HUP INT TERM

gcc -std=c17 -O0 -Wall -Wextra "$DIR/manual.c" -o "$work/c"
gcc -std=c17 -O0 -Wall -Wextra -DMISSED_CLOSE "$DIR/manual.c" -o "$work/missed"
g++ -std=c++17 -O0 -Wall -Wextra "$DIR/scoped.cpp" -o "$work/cpp"
for input in '' A AB ABC 'AB!'; do
    printf '%s' "$input" > "$work/input"
    printf 'input=[%s]\n' "$input"
    printf 'C: '
    "$work/c" "$work/input"
    printf 'C++: '
    "$work/cpp" "$work/input"
done
printf 'C missed: '
"$work/missed" "$work/input"
