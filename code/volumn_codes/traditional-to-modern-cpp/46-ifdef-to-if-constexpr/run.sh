#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-48.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-48.???????? ]] && rm -rf -- "$work"' EXIT
ulimit -c 0
cd "$work"
# Each negative test must fail for the indicated reason, not just fail to compile.
check() {
    local file=$1 expect=$2 compiler=$3 std=$4 status=ok line
    shift 4
    "$compiler" -std="$std" -Wall -Wextra -fsyntax-only "$@" "$DIR/$file" 2>diag || status=error
    line=$(awk '/: (fatal )?(error|warning): / {sub(/^.*:[0-9]+:[0-9]+: /, ""); print; exit}' diag)
    printf '%-26s %-7s %s\n' "$file" "$std" "${line:-ok}"
    if [[ "$expect" == ok ]]; then
        [[ "$status" == ok ]]
    else
        [[ "$status" == error && "$line" == *"$expect"* ]]
    fi
}

for flags in '' -DDEBUG -DDEBUG=0; do
    echo "flags=$flags"
    gcc -std=c17 $flags "$DIR/debug.c" -o c
    g++ -std=c++17 $flags "$DIR/debug.cpp" -o cpp
    ./c | tee c.out
    ./cpp | tee cpp.out
    diff -u c.out cpp.out
done
check c01_syntax.cpp 'expected' g++ c++17
check c02_name.cpp 'missing' g++ c++17
check c03_header.cpp only_on_board_48.h g++ c++17
check c04_guard.cpp ok g++ c++17
