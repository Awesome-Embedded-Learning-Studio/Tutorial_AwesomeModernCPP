#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
work=$(mktemp -d "$base/trad21.XXXXXXXX")
trap 'case "$work" in "$base"/trad21.????????) [ "${work%/*}" = "$base" ] && rm -rf -- "${work:?}" ;; esac' EXIT
trap 'exit 1' HUP INT TERM
export TMPDIR="$work"
cd "$work"

g++ -std=c++17 -O2 -c "$DIR/widget_impl.cpp" -o impl.o
gcc -std=c17 -O2 -c "$DIR/caller_c.c" -o caller.o
echo "=== C 调用方找的符号 ==="
nm caller.o > symbols
grep ' U ' symbols
echo "=== C++ 实现导出的符号 ==="
nm impl.o > symbols
grep ' T ' symbols
echo "=== sizeof(Widget):实现里 vs 调用方里 ==="
cat > size_impl.cpp <<'EOC'
#include "widget_impl.cpp"
#include <cstdio>
int main() { std::printf("impl sees sizeof(Widget)=%zu\n", sizeof(Widget)); return 0; }
EOC
g++ -std=c++17 -I"$DIR" size_impl.cpp -o size_impl
./size_impl
echo "(调用方的 .o 里没有 sizeof(Widget)，它只有 Widget*)"
echo "=== 链接运行 ==="
g++ caller.o impl.o -o example
./example
