#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-53.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-53.???????? ]] && rm -rf -- "$work"' EXIT
ulimit -c 0
cd "$work"
unset LD_LIBRARY_PATH
for mode in default hidden; do
    g++ -std=c++17 -fPIC -shared -fvisibility="$mode" "$DIR/add.cpp" -o libcalc.so
    gcc -std=c17 "$DIR/caller.c" -L. -lcalc -Wl,-rpath,'$ORIGIN' -o caller
    echo "$mode"
    readelf -SW libcalc.so | awk '/\.dynsym|\.dynstr/'
    readelf -W --dyn-syms libcalc.so | awk '$NF=="add" || $NF=="detail"'
    readelf -p .dynstr libcalc.so | awk '/ (add|detail)$/'
    objdump -T libcalc.so | awk '$NF=="add" || $NF=="detail"'
    nm libcalc.so | awk '$NF=="detail"'
    readelf -W --dyn-syms caller | awk '$NF=="add"'
    ./caller
done
