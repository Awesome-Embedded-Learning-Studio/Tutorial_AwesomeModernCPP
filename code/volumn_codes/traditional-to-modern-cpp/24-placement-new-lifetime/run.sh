#!/bin/sh
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
base=$(CDPATH= cd -- "${TMPDIR:-/tmp}" && pwd -P)
T=$(mktemp -d "$base/trad10.XXXXXXXX")
trap 'case "$T" in "$base"/trad10.????????) [ "${T%/*}" = "$base" ] && rm -rf -- "${T:?}" ;; esac' EXIT
trap 'exit 129' HUP
trap 'exit 130' INT
trap 'exit 143' TERM

CXX=${CXX:-g++}
for f in d01_placement_new d02_lifetime_bug d03_std_optional d04_std_launder; do
    printf "== %s ==\n" "$f"
    "$CXX" -std=c++17 -Wall -Wextra "$DIR/$f.cpp" -o "$T/$f"
    "$T/$f"
done
echo "== -O2 看 launder 的差别 =="
cat > "$T/trad10_no_launder.cpp" <<'EOC'
#include <cstdio>
#include <new>
struct X { const int n; };
int main() {
    X* p = new X{3};
    int a = p->n;
    new (p) X{5};
    int b = p->n;             // 故意不 launder，看 -O2 缓存了没
    std::printf("a=%d b=%d\n", a, b);
    return 0;
}
EOC
"$CXX" -std=c++17 -O2 "$T/trad10_no_launder.cpp" -o "$T/no_launder"
"$T/no_launder"
