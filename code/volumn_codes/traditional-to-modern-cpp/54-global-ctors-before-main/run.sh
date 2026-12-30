#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-55.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-55.???????? ]] && rm -rf -- "$work"' EXIT
ulimit -c 0
cd "$work"
gcc -std=c17 -no-pie -DC_ONLY "$DIR/mark.c" -o c
./c
gcc -std=c17 -c "$DIR/mark.c" -o mark.o
g++ -std=c++17 -O0 -no-pie "$DIR/objects.cpp" mark.o -o normal
./normal
for obj in crt1.o crti.o crtbegin.o; do
    echo "$obj"
    nm "$(gcc -print-file-name="$obj")" | awk '/ _init$| _start$|frame_dummy|__libc_start_main/'
done
objdump -d --disassemble=_start normal | awk '/__libc_start_main/'
for bin in normal bare; do
    if [[ $bin == bare ]]; then
        g++ -std=c++17 -O0 -no-pie -nostartfiles -DCUSTOM -Wl,-e,my_entry "$DIR/objects.cpp" mark.o -o bare
        ./bare
    fi
    readelf -h "$bin" | awk '/Entry point/'
    readelf -d "$bin" | awk '/INIT/'
    readelf -x .init_array "$bin"
    nm -n "$bin" | awk '/ (_start|my_entry|_init|early|frame_dummy|_GLOBAL__sub_I_.*)$/'
done
