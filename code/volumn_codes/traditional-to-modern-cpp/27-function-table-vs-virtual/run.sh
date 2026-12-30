#!/bin/sh
set -eu
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
work=$(mktemp -d "$base/trad13.XXXXXXXX")
trap 'case "$work" in "$base"/trad13.????????) [ "${work%/*}" = "$base" ] && rm -rf -- "${work:?}" ;; esac' EXIT
trap 'exit 1' HUP INT TERM
export TMPDIR="$work"
cd "$work"

echo "=== C function table ==="
gcc -std=c17 -Wall -Wextra "$DIR/func_table.c" -o table
./table
echo "=== C++ virtual ==="
g++ -std=c++17 -Wall -Wextra "$DIR/virtual.cpp" -o virtual
./virtual
