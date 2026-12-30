#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-58.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-58.???????? ]] && rm -rf -- "$work"' EXIT
ulimit -c 0
cd "$work"
flags=(-O0 -no-pie -nostartfiles -fno-stack-protector -Wl,-e,my_entry)
gcc -std=c17 "${flags[@]}" "$DIR/entry.c" -Wl,--no-as-needed -lc -o dynamic
gcc -std=c17 "${flags[@]}" -static "$DIR/entry.c" -o minimal
g++ -x c++ -std=c++17 "${flags[@]}" -static "$DIR/entry.c" -o cpp
gcc -std=c17 -static -no-pie "$DIR/normal.c" -o normal
size dynamic minimal cpp normal
for bin in dynamic minimal cpp normal; do
    echo "$bin"
    readelf -l "$bin" | awk '/INTERP/'
    strace -qq -o trace "./$bin"
    awk '/^[a-zA-Z_0-9]+\(/ {n++; sub(/\(.*/,""); calls[$0]++} END {print "syscalls including execve:",n; for (c in calls) print c, calls[c]}' trace | sort
    if [[ $bin == minimal ]]; then
        awk '/^(write|exit)\(/' trace
        nm -u minimal
    fi
done
