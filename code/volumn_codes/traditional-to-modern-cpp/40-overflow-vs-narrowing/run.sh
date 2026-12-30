#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-42.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-42.???????? ]] && rm -rf -- "$work"' EXIT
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

check c01_list.cpp narrowing g++ c++20 -pedantic-errors
flags=(-O0 -Wconversion -fsanitize=undefined -fno-sanitize-recover=undefined)
for std in c17 c++20; do
    if [[ $std == c17 ]]; then cc=gcc; lang=c; else cc=g++; lang=c++; fi
    "$cc" -std="$std" -x "$lang" "${flags[@]}" "$DIR/arithmetic.c" -o calc
    ./calc
    if ./calc overflow 2>ubsan; then exit 1; fi
    awk '/runtime error: signed integer overflow/ {print; found=1} END {exit !found}' ubsan
done
extra=()
if [[ -n ${GSL_INCLUDE:-} ]]; then extra+=(-I"$GSL_INCLUDE"); fi
if g++ -std=c++20 "${extra[@]}" -x c++ -fsyntax-only - <<< '#include <gsl/narrow>' 2>/dev/null; then
    extra+=(-DUSE_GSL)
else
    echo 'GSL absent: only std::in_range (set GSL_INCLUDE to Microsoft GSL include directory)'
fi
g++ -std=c++20 "${extra[@]}" "$DIR/checked.cpp" -o checked
./checked
