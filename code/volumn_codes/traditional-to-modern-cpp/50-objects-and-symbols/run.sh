#!/usr/bin/env bash
# 同一个功能的 C 与 C++ 目标文件对照,再看符号名。GCC 16.2.1,x86-64 Linux,Itanium ABI。
set -euo pipefail
export LC_ALL=C
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
cd -- "$(dirname -- "$0")"
CC=${CC:-gcc}; CXX=${CXX:-g++}
T=$(mktemp -d "$base/trad02.XXXXXXXX")
trap 'case "$T" in "$base"/trad02.????????) [ "${T%/*}" = "$base" ] && rm -rf -- "${T:?}" ;; esac' EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

echo "===== 一、同一个功能的目标文件大小 ====="
"$CC" -std=c17 -O0 -c add_c.c -o "$T/add_c.o"
"$CXX" -std=c++17 -O0 -c add_cpp.cpp -o "$T/add_cpp.o"
(cd "$T" && size add_c.o add_cpp.o)
echo
echo "===== 二、符号表:nm 看到的原样符号名 ====="
echo "--- add_c.o ---"; nm "$T/add_c.o"
echo "--- add_cpp.o ---"; nm "$T/add_cpp.o"
echo
echo "===== 三、c++filt 把符号名翻译回人话 ====="
nm "$T/add_cpp.o" | awk '{print $NF}' | c++filt
echo
echo "===== 四、反汇编:两个版本里 add 这个函数的机器码 ====="
echo "--- add_c.o ---"; objdump -d "$T/add_c.o" --no-show-raw-insn | awk '/<add>:/,/ret/'
echo "--- add_cpp.o (取 int 版本) ---"; objdump -d "$T/add_cpp.o" --no-show-raw-insn | awk '/<_Z3addii>:/,/ret/'
echo
echo "===== 五、同一个模板在两个目标文件里各一份,链接后只剩一份 ====="
"$CXX" -std=c++17 -O0 -c tu1.cpp -o "$T/tu1.o"
"$CXX" -std=c++17 -O0 -c tu2.cpp -o "$T/tu2.o"
echo "--- tu1.o 里 twice<int> 的符号与类型(大写 W 是弱符号) ---"; nm "$T/tu1.o" | grep twice
echo "--- tu2.o ---"; nm "$T/tu2.o" | grep twice
cat > "$T/main_link.cpp" <<'INNER'
int use_twice_1(); int use_twice_2();
int main() { return use_twice_1() + use_twice_2(); }
INNER
"$CXX" -std=c++17 -O0 "$T/main_link.cpp" "$T/tu1.o" "$T/tu2.o" -o "$T/linked"
echo "--- 链接后的可执行文件里,twice<int> 还有几份(弱符号 W 也算) ---"
nm -C "$T/linked" > "$T/symbols"
grep 'twice<int>' "$T/symbols"
awk '/ [TW] .*twice<int>/ {n++} END {print "份数:", n+0}' "$T/symbols"
echo
echo "===== 六、extern \"C\" 让 C++ 的函数能被 C 调用 ====="
cat > "$T/call_from_c.c" <<'INNER'
extern int c_add(int, int);
int caller(void) { return c_add(1, 2); }
INNER
"$CC" -std=c17 -O0 -c "$T/call_from_c.c" -o "$T/call_from_c.o"
"$CC" -std=c17 -O0 -c extern_c_main.c -o "$T/main.o"
"$CC" "$T/main.o" "$T/call_from_c.o" "$T/add_cpp.o" -o "$T/mixed"
"$T/mixed"
echo "--- 对照:去掉 extern \"C\" 之后同一个链接会怎样 ---"
sed 's/extern "C" //' add_cpp.cpp > "$T/add_cpp_noextern.cpp"
"$CXX" -std=c++17 -O0 -c "$T/add_cpp_noextern.cpp" -o "$T/add_cpp_noextern.o"
if "$CC" "$T/main.o" "$T/call_from_c.o" "$T/add_cpp_noextern.o" -o "$T/mixed_bad" 2>"$T/link.log"; then
  echo '去掉 extern "C" 后链接意外通过' >&2
  exit 1
else
  rc=$?
  if [[ $rc != 1 ]] || ! grep -E 'undefined (reference|symbol).*c_add' "$T/link.log" | sed 's/^/  /'; then
    cat "$T/link.log" >&2
    exit "$rc"
  fi
fi
