#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
work=$(mktemp -d "$base/trad18.XXXXXXXX")
trap 'case "$work" in "$base"/trad18.????????) [ "${work%/*}" = "$base" ] && rm -rf -- "${work:?}" ;; esac' EXIT
trap 'exit 1' HUP INT TERM
export TMPDIR="$work"
cd "$work"

show_sum() {
    nm -C "$1" > symbols
    grep 'Pair.*sum' symbols
}

g++ -std=c++17 -O0 -c "$DIR/tu1.cpp" -o tu1.o
g++ -std=c++17 -O0 -c "$DIR/tu2.cpp" -o tu2.o
echo "=== 链接前:tu1.o 的弱符号 ==="
show_sum tu1.o
echo "=== 链接前:tu2.o 的弱符号 ==="
show_sum tu2.o
echo "=== 链接前:两个 .o 各多大 ==="
stat -c '%s %n' tu1.o tu2.o
echo "=== 链接后:可执行文件里 Pair<int>::sum 几份 ==="
g++ -std=c++17 -O0 "$DIR/main.cpp" tu1.o tu2.o -o example
show_sum example
echo "(W 是弱符号，本例链接后只剩一份整数版本)"
echo "=== extern template 显式实例化声明:tu2 不生成,只引用 ==="
sed '/^#include "pair.h"/a extern template struct Pair<int>;' "$DIR/tu2.cpp" > tu2b.cpp
g++ -std=c++17 -O0 -c -I"$DIR" tu2b.cpp -o tu2b.o
echo "--- tu2b.o(有 extern template)的 Pair<int> ---"
nm -C tu2b.o > symbols
grep ' U Pair<int>::sum' symbols
grep 'Pair' symbols
