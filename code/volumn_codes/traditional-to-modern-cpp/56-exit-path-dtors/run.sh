#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-57.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-57.???????? ]] && rm -rf -- "$work"' EXIT
ulimit -c 0
cd "$work"
gcc -std=c17 -DC_ONLY "$DIR/hooks.c" -o c
printf 'C return: '
./c
printf '\n'
gcc -std=c17 -c "$DIR/hooks.c" -o hooks.o
g++ -std=c++17 "$DIR/exits.cpp" hooks.o -o cpp
for mode in return exit _exit abort terminate quick_exit; do
    rc=0
    { ./cpp "$mode" >events; } 2>diagnostic || rc=$?
    printf '%-12s events=[%s] status=%d\n' "$mode" "$(<events)" "$rc"
    case "$mode" in
        abort|terminate) [[ $rc == 134 ]];;
        *) [[ $rc == 0 ]];;
    esac
done
