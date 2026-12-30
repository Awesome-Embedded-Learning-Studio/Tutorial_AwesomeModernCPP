#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
T=$(mktemp -d "$base/trad07.XXXXXXXX")
trap 'case "$T" in "$base"/trad07.????????) [ "${T%/*}" = "$base" ] && rm -rf -- "${T:?}" ;; esac' EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

for f in "$DIR"/d0*.cpp; do
    name=${f##*/}
    printf '== %s ==\n' "$name"
    "${CXX:-g++}" -std=c++17 -Wall -Wextra "$f" -o "$T/$name.bin"
    "$T/$name.bin"
done
