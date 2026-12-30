#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-56.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-56.???????? ]] && rm -rf -- "$work"' EXIT
ulimit -c 0
cd "$work"
gcc -O0 -std=c17 "$DIR/local.c" -o c
./c
for flag in -fthreadsafe-statics -fno-threadsafe-statics; do
    echo "$flag"
    g++ -std=c++17 -O0 "$flag" -c "$DIR/local.cpp" -o local.o
    nm -CS local.o | awk '/guard variable|__cxa_guard/'
    objdump -drC local.o | awk '/<get\(\)>:/{p=1} p && /guard variable|__cxa_guard|Foo::Foo|movb|test / {print} /^$/{p=0}'
    g++ local.o -o cpp
    ./cpp
done
