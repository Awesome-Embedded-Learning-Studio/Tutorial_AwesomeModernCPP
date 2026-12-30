#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-40.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-40.???????? ]] && rm -rf -- "$work"' EXIT
ulimit -c 0
cd "$work"
for flag in -fsigned-char -funsigned-char; do
    echo "$flag"
    gcc -std=c17 "$flag" "$DIR/promote.c" -o c
    g++ -std=c++17 "$flag" "$DIR/promote.cpp" -o cpp
    ./c | tee c.out
    ./cpp | tee cpp.out
    diff -u c.out cpp.out
done
