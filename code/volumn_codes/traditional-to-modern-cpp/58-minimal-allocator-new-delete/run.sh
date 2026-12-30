#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-59.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-59.???????? ]] && rm -rf -- "$work"' EXIT
ulimit -c 0
cd "$work"
gcc -std=c17 -DC_ONLY "$DIR/pool.c" -o c
./c
flags=(-O0 -g -fsanitize=address -fno-omit-frame-pointer)
gcc -std=c17 "${flags[@]}" -c "$DIR/pool.c" -o pool.o
g++ -std=c++17 -no-pie "${flags[@]}" "$DIR/replace.cpp" pool.o -o cpp
export ASAN_OPTIONS=detect_leaks=1
./cpp
if ./cpp leak 2>report; then echo 'LeakSanitizer did not detect the control leak' >&2; exit 1; fi
awk '/LeakSanitizer:|Direct leak|SUMMARY:/ {print} /Direct leak/{found=1} END {exit !found}' report
