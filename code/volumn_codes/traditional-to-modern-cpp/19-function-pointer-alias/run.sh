#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
T=$(mktemp -d "$base/trad05.XXXXXXXX")
trap 'case "$T" in "$base"/trad05.????????) [ "${T%/*}" = "$base" ] && rm -rf -- "${T:?}" ;; esac' EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

for f in raw typedef; do
    "${CC:-gcc}" -std=c17 -Wall -Wextra "$DIR/$f.c" -o "$T/$f"
    "$T/$f"
    echo '---'
done
"${CXX:-g++}" -std=c++17 -Wall -Wextra "$DIR/using.cpp" -o "$T/using"
"$T/using"
echo "--- spiral: 原始声明和 using 版各编一遍,都能过"
"${CC:-gcc}" -std=c17 -Wall -Wextra -fsyntax-only "$DIR/spiral.c"
echo "spiral.c OK"
"${CXX:-g++}" -std=c++17 -Wall -Wextra "$DIR/spiral_alias.cpp" -o "$T/spiral_alias"
"$T/spiral_alias"
echo "spiral_alias.cpp OK (outer& 绑上了原始声明)"
