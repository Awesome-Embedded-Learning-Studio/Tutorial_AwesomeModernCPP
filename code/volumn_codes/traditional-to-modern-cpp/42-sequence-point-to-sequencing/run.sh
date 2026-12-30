#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-44.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-44.???????? ]] && rm -rf -- "$work"' EXIT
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

for std in c17 c++11 c++14 c++17; do
    if [[ $std == c17 ]]; then lang=c; cc=gcc; cl=clang; else lang=c++; cc=g++; cl=clang++; fi
    for file in c01_self.c c02_index.c; do
        check "$file" ok "$cc" "$std" -x "$lang" -Wsequence-point
        check "$file" ok "$cl" "$std" -x "$lang" -Wunsequenced
    done
done
gcc -std=c17 "$DIR/steps.c" -o steps
g++ -std=c++17 -x c++ -DDIRECT "$DIR/steps.c" -o direct
./steps | tee c.out
./direct | tee cpp.out
diff -u c.out cpp.out
