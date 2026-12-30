#!/bin/sh
# 四个年代的 Counter，各编一遍，记行数、编译时间、产物大小
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
T=$(mktemp -d "$base/trad04.XXXXXXXX")
trap 'case "$T" in "$base"/trad04.????????) [ "${T%/*}" = "$base" ] && rm -rf -- "${T:?}" ;; esac' EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM
printf "%-14s %6s %10s %10s\n" file lines compile_ms size
for f in c89_style.c c98_style.cpp c11_style.cpp c20_style.cpp; do
    lines=$(grep -cve '^\s*$' "$DIR/$f")
    case $f in
        *.c) compiler=${CC:-gcc}; std=c17 ;;
        *.cpp) compiler=${CXX:-g++}; std=c++20 ;;
    esac
    s=$(date +%s%N)
    if "$compiler" -std="$std" -Wall -Wextra "$DIR/$f" -o "$T/$f.bin"; then
        st=OK
    else
        rc=$?
        printf '%-14s %6s %10s %10s ERR\n' "$f" "$lines" - -
        exit "$rc"
    fi
    e=$(date +%s%N)
    ms=$(( (e - s) / 1000000 ))
    sz=$(stat -c %s "$T/$f.bin")
    printf "%-14s %6s %10s %10s %s\n" "$f" "$lines" "$ms" "$sz" "$st"
done
