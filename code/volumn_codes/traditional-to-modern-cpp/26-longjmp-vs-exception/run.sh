#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
T=$(mktemp -d "$base/trad12.XXXXXXXX")
trap 'case "$T" in "$base"/trad12.????????) [ "${T%/*}" = "$base" ] && rm -rf -- "${T:?}" ;; esac' EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

CXX=${CXX:-g++}
echo "=== longjmp in C (legal) ==="
"${CC:-gcc}" -std=c17 -Wall -Wextra "$DIR/longjmp_c.c" -o "$T/longjmp_c"
"$T/longjmp_c"
echo "=== longjmp in C++ (skips dtor, UB) ==="
"$CXX" -std=c++17 -Wall -Wextra "$DIR/longjmp_skips_dtor.cpp" -o "$T/longjmp_cpp" 2>"$T/diagnostics" || {
    rc=$?
    cat "$T/diagnostics" >&2
    exit "$rc"
}
awk '/: warning:/ {n++} END {print n+0}' "$T/diagnostics"
"$T/longjmp_cpp"
echo "=== throw in C++ (runs dtor) ==="
"$CXX" -std=c++17 -Wall -Wextra "$DIR/exception_runs_dtor.cpp" -o "$T/exception"
"$T/exception"
echo "=== goto out of scope in C++ (runs dtor) ==="
"$CXX" -std=c++17 -Wall -Wextra "$DIR/cleanup_table.cpp" -o "$T/cleanup"
"$T/cleanup"
echo "=== -fsanitize=undefined on longjmp C++ ==="
"$CXX" -std=c++17 -O1 -g -fsanitize=undefined -fno-sanitize-recover=undefined "$DIR/longjmp_skips_dtor.cpp" -o "$T/ubsan"
rc=0
"$T/ubsan" || rc=$?
echo "exit=$rc"
exit "$rc"
