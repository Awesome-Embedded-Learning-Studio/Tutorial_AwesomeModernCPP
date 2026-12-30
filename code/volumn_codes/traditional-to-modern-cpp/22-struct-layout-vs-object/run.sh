#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
T=$(mktemp -d "$base/trad08.XXXXXXXX")
trap 'case "$T" in "$base"/trad08.????????) [ "${T%/*}" = "$base" ] && rm -rf -- "${T:?}" ;; esac' EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

printf 'platform: '
uname -m
version=$("${CC:-gcc}" --version)
printf 'compiler: %s\n' "$version" | sed -n '1p'
echo "=== C struct layout ==="
"${CC:-gcc}" -std=c17 -Wall -Wextra "$DIR/layout.c" -o "$T/layout_c"
"$T/layout_c"
echo "=== C++ object layout (offsetof on WithVirtual warns: non-standard-layout) ==="
"${CXX:-g++}" -std=c++17 -Wall -Wextra "$DIR/layout.cpp" -o "$T/layout_cpp" 2>"$T/diagnostics" || {
    rc=$?
    cat "$T/diagnostics" >&2
    exit "$rc"
}
awk '/warning:.*offsetof/ {n++} END {print "offsetof warnings:", n+0}' "$T/diagnostics"
"$T/layout_cpp"
echo "=== packed ==="
"${CC:-gcc}" -std=c17 -Wall -Wextra "$DIR/packing.c" -o "$T/packing"
"$T/packing"
