#!/bin/sh
# 两版编汇编,看 sum 函数怎么传参数。x86_64 System V:this 和 self 都在 rdi,add 在 esi
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
T=$(mktemp -d "$base/trad11.XXXXXXXX")
trap 'case "$T" in "$base"/trad11.????????) [ "${T%/*}" = "$base" ] && rm -rf -- "${T:?}" ;; esac' EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

CC=${CC:-gcc}
CXX=${CXX:-g++}
for opt in 0 2; do
    "$CC" -std=c17 -O"$opt" -S "$DIR/c_style.c" -o "$T/c$opt.s"
    "$CXX" -std=c++17 -O"$opt" -S "$DIR/cpp_style.cpp" -o "$T/cpp$opt.s"
done

# 优化后的局部版本可能带 .isra.0 等后缀。只在当前函数的范围内筛选指令。
function_body() {
    awk -v name="$1" '
        $1 ~ ("^" name "([.][^:]*)?:$") {inside=1}
        inside && ($1 == ".size" || $1 == ".cfi_endproc") {exit}
        inside {print}
        END {if (!inside) exit 1}
    ' "$2"
}
function_body point_sum "$T/c0.s" > "$T/c_sum"
function_body _ZNK5Point3sumEi "$T/cpp0.s" > "$T/cpp_sum"
function_body main "$T/c0.s" > "$T/c_main"
function_body main "$T/cpp0.s" > "$T/cpp_main"

echo "=== -O2:两个函数体的汇编 ==="
echo "--- C: point_sum(const Point* self, int add) ---"
function_body point_sum "$T/c2.s"
echo "--- C++: Point::sum(int add) const ---"
function_body _ZNK5Point3sumEi "$T/cpp2.s"
echo "=== -O0:调用方怎么传参 ==="
echo "--- C: main 里 point_sum(&p, 10) ---"
grep -B3 'call.*point_sum' "$T/c_main" | grep -E 'lea|mov|call'
echo "--- C++: main 里 p.sum(10) ---"
grep -B3 'call.*_ZNK5Point3sumEi' "$T/cpp_main" | grep -E 'lea|mov|call'
echo "=== -O0:函数体开头,this 怎么存 ==="
echo "--- C ---"
grep -E 'movq[[:space:]]+%rdi,|movl[[:space:]]+%esi,' "$T/c_sum"
echo "--- C++ ---"
grep -E 'movq[[:space:]]+%rdi,|movl[[:space:]]+%esi,' "$T/cpp_sum"
echo "=== 符号名 ==="
"$CC" -std=c17 -O2 -c "$DIR/c_style.c" -o "$T/c.o"
"$CXX" -std=c++17 -O2 -c "$DIR/cpp_style.cpp" -o "$T/cpp.o"
nm "$T/c.o" > "$T/c.nm"
nm "$T/cpp.o" > "$T/cpp.nm"
grep sum "$T/c.nm"
grep sum "$T/cpp.nm"
echo "--- 解修饰 ---"
nm -C "$T/cpp.o" > "$T/demangled.nm"
grep sum "$T/demangled.nm"
