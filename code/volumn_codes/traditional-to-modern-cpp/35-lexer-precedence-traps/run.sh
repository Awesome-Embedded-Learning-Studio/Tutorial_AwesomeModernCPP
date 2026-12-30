#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-37.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-37.???????? ]] && rm -rf -- "$work"' EXIT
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
    check c01_tokens.c ok "$cc" "$std" -x "$lang" -Wparentheses
    check c02_comment.c 'unterminated comment' "$cc" "$std" -x "$lang"
    check c03_mask.c ok "$cc" "$std" -x "$lang" -Wparentheses
    for file in c01_tokens.c c03_mask.c; do
        "$cc" -std="$std" -x "$lang" "$DIR/$file" -o demo
        ./demo
    done
    clang -x "$lang" -std="$std" -fsyntax-only -Xclang -dump-tokens "$DIR/c01_tokens.c" 2>tokens
    awk -F"'" '/c01_tokens.c:(7|8|10|11):/ {printf "%s ", $2} END {print ""}' tokens
done
