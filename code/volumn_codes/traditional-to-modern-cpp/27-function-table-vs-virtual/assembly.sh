#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
work=$(mktemp -d "$base/trad13-asm.XXXXXXXX")
trap 'case "$work" in "$base"/trad13-asm.????????) [ "${work%/*}" = "$base" ] && rm -rf -- "${work:?}" ;; esac' EXIT
trap 'exit 1' HUP INT TERM
export TMPDIR="$work"
cd "$work"

# GCC x86-64：用函数名划分范围，局部标签的编号会随编译器变化。
show_calls() {
    sed -n '/^main:/,/^[[:space:]]*\.size[[:space:]]*main,/p' "$1" > main.s
    grep -q 'call[[:space:]]*\*' main.s
    grep -E 'movq[[:space:]]+0?\(%r[^)]*\), %r|call[[:space:]]+\*' main.s
}

gcc -std=c17 -O2 -S "$DIR/func_table.c" -o table.s
g++ -std=c++17 -O2 -S "$DIR/virtual.cpp" -o virtual.s
echo "=== C: shape_area 是一次读表加一次间接跳 ==="
sed -n '/^shape_area:/,/^[[:space:]]*\.size[[:space:]]*shape_area,/p' table.s > area.s
grep -E '^shape_area:|movq' area.s
grep -E 'jmp[[:space:]]+\*' area.s
echo "=== C: main 循环里的间接调用 ==="
show_calls table.s
echo "=== C++: main 循环里的虚调用 ==="
show_calls virtual.s
echo "=== C++: vtable 是编译器生成的符号 ==="
g++ -c virtual.s -o virtual.o
nm -C virtual.o > symbols
grep 'vtable for' symbols
echo "=== C++: Circle 构造函数写入 vptr（-O0，避免内联） ==="
g++ -std=c++17 -O0 -S "$DIR/virtual.cpp" -o ctor.s
sed -n '/^_ZN6CircleC2Ed:/,/^[[:space:]]*\.size[[:space:]]*_ZN6CircleC2Ed,/p' ctor.s > circle.s
grep -A2 'leaq.*_ZTV6Circle' circle.s
