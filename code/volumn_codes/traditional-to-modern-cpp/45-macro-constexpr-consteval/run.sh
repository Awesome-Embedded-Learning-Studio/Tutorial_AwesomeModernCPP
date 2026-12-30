#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-47.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-47.???????? ]] && rm -rf -- "$work"' EXIT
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

check c01_runtime.cpp 'constant expression' g++ c++20
check c02_address.c 'lvalue' gcc c17
gcc -std=c17 -O0 -g "$DIR/macro.c" -o macro
g++ -std=c++20 -O0 -g "$DIR/constant.cpp" -o constant
./macro
./constant
./constant arg
for file in macro constant; do
    echo "$file (-g)"
    gdb -nx -batch -ex 'print N' "./$file" 2>&1 || [[ $file == macro ]]
done
gcc -std=c17 -O0 -g3 "$DIR/macro.c" -o more
gdb -nx -batch -ex "list $DIR/macro.c:3" -ex 'info macro N' ./more
