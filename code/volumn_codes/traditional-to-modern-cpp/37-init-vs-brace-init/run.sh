#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-39.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-39.???????? ]] && rm -rf -- "$work"' EXIT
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

check c01_copy.c ok gcc c17 -Wconversion
check c01_copy.c ok g++ c++11 -x c++ -Wconversion
for std in c17 c++11; do
    if [[ $std == c17 ]]; then cc=gcc; lang=c; else cc=g++; lang=c++; fi
    "$cc" -std="$std" -x "$lang" -Wconversion "$DIR/c01_copy.c" -o demo 2>warnings
    awk '/warning:/{sub(/^.*warning: /, ""); print}' warnings
    ./demo
done
check c02_float.cpp narrowing g++ c++11
check c03_char.cpp narrowing g++ c++11
check c04_parse.cpp ok g++ c++11
check c05_member.cpp 'member' g++ c++11
g++ -std=c++11 -Wno-vexing-parse "$DIR/c04_parse.cpp" -o parse
./parse
