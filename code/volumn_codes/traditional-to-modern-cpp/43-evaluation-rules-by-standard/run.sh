#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-45.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-45.???????? ]] && rm -rf -- "$work"' EXIT
ulimit -c 0
cd "$work"
gcc -std=c17 "$DIR/control.c" -o control
./control
for tool in g++ clang++; do
    echo "$tool            c++14 c++17 c++20 c++23"
    for src in "$DIR"/c*.cpp; do
        printf '%-17s' "${src##*/}"
        for ver in 14 17 20 23; do
            if ! "$tool" -std=c++"$ver" -Wall -Wsequence-point -fsyntax-only "$src" 2>diag; then
                awk '/error:/{print; exit}' diag >&2
                exit 1
            fi
            awk '/warning:/{w=1} END {printf " %-5s", w?"warn":"ok"}' diag
            if [[ $ver == 14 ]]; then
                awk '/warning:/{sub(/^.*warning: /,"");print;exit}' diag >first
            fi
        done
        printf ' %s\n' "$(<first)"
    done
    "$tool" -std=c++14 -x c++ "$DIR/control.c" -o control
    ./control
done
