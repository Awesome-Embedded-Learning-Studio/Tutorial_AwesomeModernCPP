#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/pointers-35.XXXXXXXX)
trap 'case "$work" in /tmp/pointers-35.????????) rm -rf -- "$work" ;; esac' EXIT
trap 'exit 1' HUP INT TERM

gcc -std=c17 -O0 -Wall -Wextra "$DIR/list.c" -o "$work/c"
g++ -std=c++20 -O0 -Wall -Wextra "$DIR/pack.cpp" -o "$work/cpp"
"$work/c"
"$work/cpp"

for test in WRONG_TYPE WRONG_WRAPPER; do
    gcc -std=c17 -Wall -Wextra -Wformat=2 -Werror -D"$test" -fsyntax-only "$DIR/list.c"
    echo "C $test: accepted (not executed)"
done
if gcc -std=c17 -Wall -Wextra -Wformat=2 -Werror=format -DWRONG_SPRINTF \
    -fsyntax-only "$DIR/list.c" 2>"$work/diag"; then
    echo 'Expected a sprintf format diagnostic' >&2
    exit 1
fi
grep -m 1 'error:' "$work/diag"
for test in WRONG_TYPE WRONG_FORMAT; do
    if g++ -std=c++20 -D"$test" -fsyntax-only "$DIR/pack.cpp" 2>"$work/diag"; then
        echo "$test: expected a compile error" >&2
        exit 1
    fi
    echo "C++ $test: rejected"
    grep -m 3 -E 'error:|invalid format|invalid presentation|constraints not satisfied' "$work/diag"
done
