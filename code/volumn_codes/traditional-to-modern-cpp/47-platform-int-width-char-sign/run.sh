#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-49.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-49.???????? ]] && rm -rf -- "$work"' EXIT
ulimit -c 0
cd "$work"
for target in -m32 -m64; do
    for cc in gcc g++; do
        if [[ $cc == gcc ]]; then flags=(-x c -std=c17); else flags=(-x c++ -std=c++17); fi
        "$cc" "${flags[@]}" "$target" -c "$DIR/width.c" -o width.o
        echo "$target $cc"
        readelf -h width.o | awk '/Class:|Machine:/'
        nm -S --radix=d width.o | awk '/bytes_in_/ {print $4, $2+0}'
    done
done
for flag in -fsigned-char -funsigned-char; do
    echo "-m64 $flag"
    gcc -m64 "$flag" -std=c17 "$DIR/sign.c" -o c
    g++ -m64 "$flag" -std=c++17 "$DIR/sign.cpp" -o cpp
    ./c
    ./cpp
done
