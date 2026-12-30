#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
work=$(mktemp -d "$base/trad19.XXXXXXXX")
trap 'case "$work" in "$base"/trad19.????????) [ "${work%/*}" = "$base" ] && rm -rf -- "${work:?}" ;; esac' EXIT
trap 'exit 1' HUP INT TERM
export TMPDIR="$work"
cd "$work"

gcc -std=c17 -O2 -c "$DIR/mathlib.c" -o mathlib.o
echo "=== C 库的符号 ==="
nm mathlib.o > symbols
grep -E ' [TD] ' symbols
echo "=== 正确的调用方:include 带 extern \"C\" 的头 ==="
g++ -std=c++17 -O2 -c -I"$DIR" "$DIR/caller_with_extern.cpp" -o good.o
echo "--- 它找什么符号 ---"
nm -C good.o > symbols
grep -E 'math_add|g_calls' symbols
g++ good.o mathlib.o -o good
./good
echo "exit=$?"
echo "=== 错误的调用方:没 extern \"C\" ==="
g++ -std=c++17 -O2 -c "$DIR/caller_without_extern.cpp" -o bad.o
echo "--- 它找什么符号 ---"
nm -C bad.o > symbols
grep -E 'math_add|g_calls' symbols
echo "--- 链接 ---"
rc=0
g++ bad.o mathlib.o -o bad 2>diag || rc=$?
if [ "$rc" -ne 1 ] || ! grep -q 'undefined reference to .math_add(int, int)' diag ||
    [ "$(grep -c 'undefined reference to ' diag)" -ne 1 ]; then
    echo "预期链接器找不到 math_add(int, int)，实际退出码为 $rc" >&2
    cat diag >&2
    exit 1
fi
sed -n 's/.*undefined reference to //p' diag
