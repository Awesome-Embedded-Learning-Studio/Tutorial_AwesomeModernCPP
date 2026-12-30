#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/pointers-36.XXXXXXXX)
trap 'case "$work" in /tmp/pointers-36.????????) rm -rf -- "$work" ;; esac' EXIT
trap 'exit 1' HUP INT TERM

gcc -std=c17 -O0 -Wall -Wextra -c "$DIR/channel.c" -o "$work/channel.o"
gcc -std=c17 -O0 -Wall -Wextra "$DIR/manual.c" "$work/channel.o" -o "$work/c"
g++ -std=c++17 -O0 -Wall -Wextra "$DIR/subscription.cpp" "$work/channel.o" -o "$work/cpp"
"$work/c"
"$work/cpp"
if g++ -std=c++17 -DCOPY_TOKEN -fsyntax-only "$DIR/subscription.cpp" 2>"$work/diag"; then
    echo 'Expected copying to fail' >&2
    exit 1
fi
grep -m 1 'error:' "$work/diag"
