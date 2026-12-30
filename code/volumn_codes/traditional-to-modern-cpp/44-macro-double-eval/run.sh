#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-46.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-46.???????? ]] && rm -rf -- "$work"' EXIT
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
    check c01_increment.c ok "$cc" "$std" -x "$lang" -Wsequence-point
    "$cc" -std="$std" -x "$lang" -E -P "$DIR/c01_increment.c"
    "$cc" -std="$std" -x "$lang" "$DIR/square.c" -o square
    ./square
done
