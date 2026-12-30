#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-60.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-60.???????? ]] && rm -rf -- "$work"' EXIT
ulimit -c 0
cd "$work"
flags=(-O0 -ffreestanding -fno-stack-protector -fno-pie)
gcc -std=c17 "${flags[@]}" -c "$DIR/start.c" -o start.o
gcc -std=c17 "${flags[@]}" -DSKIP_INIT -c "$DIR/start.c" -o skip.o
g++ -std=c++17 "${flags[@]}" -fno-exceptions -fno-rtti -fuse-cxa-atexit -c "$DIR/objects.cpp" -o objects.o
nm -u objects.o
link=(-nostdlib -static -no-pie -Wl,-e,my_entry)
gcc "${link[@]}" start.o -o plain
gcc "${link[@]}" skip.o objects.o -o skipped
gcc "${link[@]}" start.o objects.o -o full
for bin in plain skipped full; do
    echo "$bin"
    readelf -SW "$bin" | awk '/\.init_array/'
    "./$bin"
done
nm -u full
size plain skipped full
[[ $(./full) == '>ABMEba' ]]
