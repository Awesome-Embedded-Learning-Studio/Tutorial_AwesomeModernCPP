#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
work=$(mktemp -d "$base/trad16.XXXXXXXX")
trap 'case "$work" in "$base"/trad16.????????) [ "${work%/*}" = "$base" ] && rm -rf -- "${work:?}" ;; esac' EXIT
trap 'exit 1' HUP INT TERM
export TMPDIR="$work"
cd "$work"

show_symbols() {
    nm "$@" > symbols
    grep -E ' [TDB] ' symbols > selected
    sort selected
}

show_sections() {
    size -A "$1" > sections
    grep -E '^\.(text|data|rodata|bss|comment|note)' sections
}

gcc -std=c17 -O2 -c "$DIR/impl.c" -o impl-c.o
g++ -std=c++17 -O2 -c "$DIR/impl.cpp" -o impl-cpp.o
echo "=== 大小 ==="
stat -c '%s %n' impl-c.o impl-cpp.o
echo "=== 符号表(C) ==="
show_symbols impl-c.o
echo "=== 符号表(C++，修饰名) ==="
show_symbols impl-cpp.o
echo "=== 符号表(C++，解修饰) ==="
show_symbols -C impl-cpp.o
echo "=== 节区 ==="
echo "--- C ---"
show_sections impl-c.o
echo "--- C++ ---"
show_sections impl-cpp.o

echo "=== C 版加 extern \"C\" 包装后,C++ 能不能调 ==="
cat > call.cpp <<'EOC'
extern "C" int add(int, int);
int main() { return add(1, 2); }
EOC
g++ -std=c++17 call.cpp impl-c.o -o call
rc=0
./call || rc=$?
if [ "$rc" -ne 3 ]; then
    echo "main 应该返回 3，实际退出码为 $rc" >&2
    exit 1
fi
echo "exit=$rc (3 是 add 的返回,main 返回 3)"

echo "=== 不加 extern \"C\" 直接调 C 的 add,链接报什么 ==="
cat > call2.cpp <<'EOC'
int add(int, int);
int main() { return add(1, 2); }
EOC
g++ -std=c++17 -c call2.cpp -o call2.o
rc=0
g++ call2.o impl-c.o -o call2 2>diag || rc=$?
if [ "$rc" -ne 1 ] || ! grep -q 'undefined reference to .add(int, int)' diag ||
    [ "$(grep -c 'undefined reference to ' diag)" -ne 1 ]; then
    echo "预期链接器找不到 add(int, int)，实际退出码为 $rc" >&2
    cat diag >&2
    exit 1
fi
sed -n 's/.*undefined reference to //p' diag
