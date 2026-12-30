#!/bin/sh
set -eu
export LC_ALL=C
case "$#:${1-}" in
    0:) ;;
    1:--sanitize)
        export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1
        set -- -g -fsanitize=address,undefined -fno-omit-frame-pointer ;;
    *) echo 'Usage: sh run.sh [--sanitize]' >&2; exit 2 ;;
esac
script=$(realpath -e -- "$0")
src=$(dirname "$script")
tmp=$(mktemp -d /tmp/vec14.XXXXXXXX)
readonly tmp
cleanup() {
    case "$tmp" in
        /tmp/vec14.????????) [ "$(realpath -e -- "$tmp")" = "$tmp" ] || exit 1 ;;
        *) exit 1 ;;
    esac
    rm -f -- "${tmp:?}/c" "$tmp/cpp"
    rmdir -- "$tmp"
}
trap cleanup EXIT
trap 'exit 1' HUP INT TERM

echo '=== C17 ==='
gcc -std=c17 -Wall -Wextra "$@" "$src/vector_c.c" -o "$tmp/c"
"$tmp/c"
echo '=== C17: wrong read (compile only) ==='
gcc -std=c17 -Wall -Wextra -DWRONG_READ -fsyntax-only "$src/vector_c.c"

echo '=== C++17 ==='
g++ -std=c++17 -Wall -Wextra "$@" "$src/vector_template.cpp" -o "$tmp/cpp"
"$tmp/cpp"
echo '=== C++17: t.push(42) (expected error) ==='
if diag=$(g++ -std=c++17 -DWRONG_TYPE -fsyntax-only -fdiagnostics-color=never \
    "$src/vector_template.cpp" 2>&1); then
    echo 'Unexpected success: t.push(42)' >&2
    exit 1
else
    status=$?
fi
# 只有这次调用的类型错误算通过。编译器启动失败或夹杂其他错误都得报出来。
if [ "$status" -ne 1 ] || ! printf '%s\n' "$diag" | awk '
    /error:/ { errors++ }
    /error: cannot convert .*int.*std::.*string|error: no matching function .*::push\(int\)/ { type_error = 1 }
    /t\.push\(42\)/ { call = 1 }
    END { exit !(errors == 1 && type_error && call) }
'; then
    printf '%s\n' "$diag" >&2
    exit 1
fi
printf '%s\n' "$diag" | awk '/error:/'
