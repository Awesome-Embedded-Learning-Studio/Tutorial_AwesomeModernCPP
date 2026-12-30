#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-38.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-38.???????? ]] && rm -rf -- "$work"' EXIT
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

for std in c17 c++17; do
    if [[ $std == c17 ]]; then cc=gcc; lang=c; else cc=g++; lang=c++; fi
    "$cc" -std="$std" -x "$lang" "$DIR/c01_pair.c" -o pair
    ./pair
    check c02_star.c 'error:' "$cc" "$std" -x "$lang"
    check c04_value.c 'read-only' "$cc" "$std" -x "$lang"
    check c05_pointer.c 'read-only' "$cc" "$std" -x "$lang"
done
check c03_text.c ok gcc c17 -pedantic-errors
check c03_text.c 'string constant' g++ c++11 -x c++ -pedantic-errors
check c06_types.cpp ok g++ c++17
