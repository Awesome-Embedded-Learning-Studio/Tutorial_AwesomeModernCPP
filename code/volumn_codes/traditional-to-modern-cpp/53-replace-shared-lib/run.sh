#!/usr/bin/env bash
set -euo pipefail
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/trad-54.XXXXXXXX)
trap '[[ "$work" == /tmp/trad-54.???????? ]] && rm -rf -- "$work"' EXIT
ulimit -c 0
cd "$work"
unset LD_LIBRARY_PATH
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:exitcode=71
build() {
    local dir=$1 soname=$2 version=$3
    shift 3
    mkdir "$dir"
    g++ -std=c++17 -O0 -g -fPIC -shared -fsanitize=address "$DIR/lib.cpp" "$@" \
        -Wl,-soname,"$soname" -Wl,--version-script="$DIR/$version.map" -o "$dir/$soname"
    readelf -W --dyn-syms "$dir/$soname" | awk '/ (fill|extra)@@/ {print $NF}'
}
build v1 libpair.so.1 v1
# Link once. Each run sees only the library in the selected directory.
gcc -std=c17 -O0 -g -no-pie -fsanitize=address "$DIR/caller.c" -Lv1 -l:libpair.so.1 -o caller
readelf -d caller | awk '/NEEDED.*libpair/'
readelf -W --dyn-syms caller | awk '/ fill@/ {print $(NF-1)}'
LD_LIBRARY_PATH=./v1 ./caller
build plus libpair.so.1 v1 -DEXTRA
LD_LIBRARY_PATH=./plus ./caller
build wide libpair.so.1 v1 -DWIDE
rc=0
LD_LIBRARY_PATH=./wide ./caller 2>bad || rc=$?
awk '/^caller=|^library=|ERROR: AddressSanitizer|WRITE of size/' bad
[[ $rc == 71 && $(<bad) == *stack-buffer-overflow* ]]
build major libpair.so.2 v2 -DWIDE
if LD_LIBRARY_PATH=./major ./caller 2>missing; then exit 1; fi
awk '/libpair.so.1/ {print; found=1} END{exit !found}' missing
build renamed libpair.so.1 v2 -DWIDE
if LD_LIBRARY_PATH=./renamed ./caller 2>wrong; then exit 1; fi
awk '/CALC_1/ {print; found=1} END{exit !found}' wrong
