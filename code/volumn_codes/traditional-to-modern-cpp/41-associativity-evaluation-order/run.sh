#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-43.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-43.???????? ]] && rm -rf -- "$work"' EXIT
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

for tool in gcc g++ clang clang++; do
    case $tool in *++) lang=c++; std=c++17;; *) lang=c; std=c17;; esac
    echo "$tool"
    check c01_conflict.c ok "$tool" "$std" -x "$lang" -Wsequence-point
    "$tool" -O0 -std="$std" -x "$lang" "$DIR/calls.c" -o calls
    ./calls
done
