#!/bin/sh
# 把五个点分别交给 gcc 的五个标准档，记下每个档是编过、警告还是报错
# 用法: ./run.sh [gcc]
set -eu
export LC_ALL=C
CC=${1:-${CC:-gcc}}
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
# 先排除编译器不可用或不支持所选标准，避免把工具错误记成案例结果。
for std in gnu89 c99 c11 c17 c23; do
    printf 'int probe;\n' | "$CC" -std="$std" -x c -c -o /dev/null -
done
printf "%-22s" "file"
for std in gnu89 c99 c11 c17 c23; do printf "%-8s" "$std"; done
echo
for f in d01_auto d02_implicit_decl d03_knr_params d04_bool_keywords d05_typeof; do
    printf "%-22s" "$f"
    for std in gnu89 c99 c11 c17 c23; do
        if out=$("$CC" -std="$std" -Wall -c "$DIR/$f.c" -o /dev/null 2>&1); then
            case $out in *': warning:'*) result=warn ;; *) result=ok ;; esac
        else
            rc=$?
            case "$rc:$out" in
                1:*"$f.c:"*': error:'*) result=error ;;
                *) printf '\n%s (%s): %s\n' "$f" "$std" "$out" >&2; exit "$rc" ;;
            esac
        fi
        printf '%-8s' "$result"
    done
    echo
done
