#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
T=$(mktemp -d "$base/trad09.XXXXXXXX")
trap 'case "$T" in "$base"/trad09.????????) [ "${T%/*}" = "$base" ] && rm -rf -- "${T:?}" ;; esac' EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

CXX=${CXX:-g++}
echo "=== union (C) ==="
"${CC:-gcc}" -std=c17 -Wall -Wextra "$DIR/union_read.c" -o "$T/union"
"$T/union"
echo "=== memcpy (C++) ==="
"$CXX" -std=c++17 -Wall -Wextra "$DIR/memcpy_read.cpp" -o "$T/memcpy"
"$T/memcpy"
echo "=== bit_cast (C++20) ==="
"$CXX" -std=c++20 -Wall -Wextra "$DIR/bitcast_read.cpp" -o "$T/bitcast"
"$T/bitcast"
echo "=== pointer cast (UB) ==="
"$CXX" -std=c++17 -Wall -Wextra "$DIR/wrong_pointer_read.cpp" -o "$T/cast" 2>"$T/diagnostics" || {
    rc=$?
    cat "$T/diagnostics" >&2
    exit "$rc"
}
awk '/: warning:/ {n++} END {print n+0}' "$T/diagnostics"
"$T/cast"
echo "=== -fsanitize=undefined on pointer cast ==="
"$CXX" -std=c++17 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined "$DIR/wrong_pointer_read.cpp" -o "$T/ubsan"
rc=0
"$T/ubsan" || rc=$?
echo "exit=$rc"
exit "$rc"
