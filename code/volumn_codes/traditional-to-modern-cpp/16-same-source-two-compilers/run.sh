#!/usr/bin/env bash
# 把同一份源码分别交给 C 编译器和 C++ 编译器，记录诊断与运行结果。
# 用法: ./run.sh [C 标准] [C++ 标准]，默认 c17 / c++17。换编译器用环境变量 CC / CXX。
set -euo pipefail
export LC_ALL=C
CC=${CC:-gcc}; CXX=${CXX:-g++}
CSTD=${1:-c17}; CXXSTD=${2:-c++17}
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
cd -- "$(dirname -- "$0")"
T=$(mktemp -d "$base/trad01.XXXXXXXX")
trap 'case "$T" in "$base"/trad01.????????) [ "${T%/*}" = "$base" ] && rm -rf -- "${T:?}" ;; esac' EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

# 不同标准和编译器可以给出不同判决。只把源文件本身的诊断记入表格。
compile() {
  local f=$1 lang=$2 log rc
  shift 2
  log="$T/$f.$lang.log"
  if "$@" -Wall -c "$f.c" -o "$T/$f.$lang.o" >"$log" 2>&1; then
    echo '通过'
  else
    rc=$?
    if [[ $rc != 1 || $f == d01_sizeof_char_literal ]] || ! grep -Eq "^$f[.]c:[0-9]+(:[0-9]+)?: error:" "$log"; then
      cat "$log" >&2
      echo "$f.c ($lang): 编译器退出码 $rc" >&2
      return "$rc"
    fi
    sed -n '/: error: / { s/.*: error: /错误: /; p; q; }' "$log"
  fi
}

printf "%-26s | %-30s | %-30s\n" "源码" "$CC -std=$CSTD" "$CXX -x c++ -std=$CXXSTD"
printf "%-26s-+-%-30s-+-%-30s\n" "--------------------------" "------------------------------" "------------------------------"
for f in d01_sizeof_char_literal d02_knr_definition d03_empty_parameter_list d04_void_pointer_conversion \
         d05_enum_assignment d06_struct_tag d07_implicit_int_main d07b_goto_over_init \
         d08_keyword_as_identifier d09_auto_storage_class; do
  c_msg=$(compile "$f" c "$CC" "-std=$CSTD")
  cxx_msg=$(compile "$f" cpp "$CXX" -x c++ "-std=$CXXSTD")
  printf "%-26s | %-30s | %-30s\n" "$f" "$c_msg" "$cxx_msg"
done
# 两边都要先编译成功，只有 C 链接时的 kLimit 重定义是预期错误。
for f in d10a_const_linkage d10b_const_linkage_main; do
  "$CC" "-std=$CSTD" -Wall -c "$f.c" -o "$T/$f.c.o"
  "$CXX" -x c++ "-std=$CXXSTD" -Wall -c "$f.c" -o "$T/$f.cpp.o"
done
if "$CC" "$T"/d10*.c.o -o "$T/_c_link" 2>"$T/link.log"; then
  echo 'd10: C 链接意外通过' >&2
  exit 1
else
  rc=$?
  if [[ $rc != 1 ]] || ! grep -Eq '(multiple definition|duplicate symbol).*kLimit' "$T/link.log"; then
    cat "$T/link.log" >&2
    exit "$rc"
  fi
  reason=$(grep -m1 -oE 'multiple definition|duplicate symbol' "$T/link.log")
fi
"$CXX" "$T"/d10*.cpp.o -o "$T/_cxx_link"
printf "%-26s | %-30s | %-30s\n" "d10_const_linkage(链接)" "链接错误: $reason" '链接通过'
# 两边都通过的程序，运行结果
echo
echo "--- 两边都通过的程序，各自的运行输出 ---"
f=d01_sizeof_char_literal
"$CC" "$T/$f.c.o" -o "$T/_c_run"
"$CXX" "$T/$f.cpp.o" -o "$T/_cxx_run"
printf "%-26s C:   " "$f"
"$T/_c_run"
printf "%-26s C++: " "$f"
"$T/_cxx_run"
printf "%-26s C++: " "d10_const_linkage"
"$T/_cxx_link"
# 完整诊断
echo
echo "--- 完整诊断(C++ 编译器一侧) ---"
for f in d02_knr_definition d03_empty_parameter_list d04_void_pointer_conversion d05_enum_assignment d07b_goto_over_init d08_keyword_as_identifier d09_auto_storage_class; do
  echo "[$f.c]"
  awk '/: error:/ && ++n <= 2' "$T/$f.cpp.log"
done
echo "--- 完整诊断(C 编译器一侧) ---"
for f in d06_struct_tag d07_implicit_int_main; do
  echo "[$f.c]"
  awk '/: error:/ && ++n <= 2' "$T/$f.c.log"
done
echo "--- C 编译器一侧放行但给了警告的 ---"
for f in d02_knr_definition d03_empty_parameter_list d05_enum_assignment d07b_goto_over_init; do
  echo "[$f.c]"
  awk '/: warning:/ {print; exit}' "$T/$f.c.log"
done
