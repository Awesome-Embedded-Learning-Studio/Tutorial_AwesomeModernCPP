#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
work=$(mktemp -d "$base/trad15.XXXXXXXX")
trap 'case "$work" in "$base"/trad15.????????) [ "${work%/*}" = "$base" ] && rm -rf -- "${work:?}" ;; esac' EXIT
trap 'exit 1' HUP INT TERM
export TMPDIR="$work"
cd "$work"

echo "=== with iterators + concepts ==="
g++ -std=c++20 -Wall -Wextra "$DIR/with_iterators.cpp" -o with_iterators
./with_iterators
echo "=== without iterators: std::sort 报什么 ==="
rc=0
g++ -std=c++20 -fsyntax-only "$DIR/no_iterators.cpp" 2>diag || rc=$?
if [ "$rc" -ne 1 ] || ! grep -q "error: .*has no member named 'begin'" diag ||
    ! grep -q "error: .*has no member named 'end'" diag || [ "$(grep -c 'error:' diag)" -ne 2 ]; then
    echo "预期编译器只报告缺少 begin 和 end，实际退出码为 $rc" >&2
    cat diag >&2
    exit 1
fi
sed -n 's/^.*: error: /error: /p' diag
