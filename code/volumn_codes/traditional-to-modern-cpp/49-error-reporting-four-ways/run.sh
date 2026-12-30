#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-51.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-51.???????? ]] && rm -rf -- "$work"' EXIT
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

check c01_old.cpp expected g++ c++20
gcc -std=c17 "$DIR/read.c" -o c
gcc -std=c17 -DLIB_ONLY -c "$DIR/read.c" -o read.o
g++ -std=c++23 "$DIR/read.cpp" read.o -o cpp
./c ./missing.cfg
./cpp ./missing.cfg
awk '/\/\/ begin/ {label=$3; n=0; next} /\/\/ end/ {print label, n, "lines"; label=""} label {n++}' "$DIR/read.c" "$DIR/read.cpp"
