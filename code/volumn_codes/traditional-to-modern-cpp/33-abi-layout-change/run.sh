#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
work=$(mktemp -d "$base/trad20.XXXXXXXX")
trap 'case "$work" in "$base"/trad20.????????) [ "${work%/*}" = "$base" ] && rm -rf -- "${work:?}" ;; esac' EXIT
trap 'exit 1' HUP INT TERM
export TMPDIR="$work"
cd "$work"
ulimit -c 0

echo "=== 库 v1 的符号 ==="
g++ -std=c++17 -O2 -c "$DIR/v1/widget.cpp" -o v1.o
nm -C v1.o > symbols
grep ' T ' symbols
echo "=== 库 v2 的符号(和 v1 一样,符号名不含布局信息) ==="
g++ -std=c++17 -O2 -c "$DIR/v2/widget.cpp" -o v2.o
nm -C v2.o > symbols
grep ' T ' symbols
echo "=== 调用方按 v1 头编,链 v1 库 ==="
g++ -std=c++17 -O2 -I"$DIR/v1" -c "$DIR/caller_old.cpp" -o call-v1.o
g++ call-v1.o v1.o -o ok-v1
./ok-v1
echo "=== 调用方按 v1 头编,链 v2 库:布局对不上 ==="
g++ call-v1.o v2.o -o mismatch
# 只记录错配程序的运行结果。它可能异常终止，也可能返回 0。
rc=0
./mismatch || rc=$?
echo "exit=$rc"
case "$rc" in 126|127) exit "$rc" ;; esac
echo "=== 调用方按 v2 头编,链 v2 库 ==="
g++ -std=c++17 -O2 -I"$DIR/v2" -c "$DIR/caller_old.cpp" -o call-v2.o
g++ call-v2.o v2.o -o ok-v2
./ok-v2
