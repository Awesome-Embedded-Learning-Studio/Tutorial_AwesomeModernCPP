#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-52.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-52.???????? ]] && rm -rf -- "$work"' EXIT
ulimit -c 0
cd "$work"
unset LD_LIBRARY_PATH
g++ -std=c++17 -fPIC -shared -Wl,-soname,libcalc.so.1 "$DIR/add.cpp" -o libcalc.so.1.0
ln -s libcalc.so.1.0 libcalc.so.1
ln -s libcalc.so.1 libcalc.so
gcc -std=c17 "$DIR/caller.c" -L. -lcalc -Wl,-rpath,'$ORIGIN' -o caller
readelf -d libcalc.so.1.0 | awk '/SONAME/'
readelf -d caller | awk '/NEEDED|RUNPATH|RPATH/'
ldd ./caller | awk '/libcalc/'
./caller
