#!/bin/sh
# 每个案例编一遍,记编过还是编不过,编不过的贴第一行 error(警告不算编不过,诊断引完整首行)
set -eu
export LC_ALL=C
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
for f in c01_ptr_to_const.c c02_ptr_to_const_reassign.c c03_const_ptr.c c04_const_ptr_reassign.c \
         c05_const_ref_assign.cpp c06_const_obj_call_const.cpp c07_const_obj_call_nonconst.cpp \
         c08_const_method_modifies.cpp c09_const_method_calls_nonconst.cpp c10_int_const_same.cpp; do
    case $f in
        *.c) compiler=${CC:-gcc}; std=c17 ;;
        *.cpp) compiler=${CXX:-g++}; std=c++17 ;;
    esac
    case $f in
        c01_*|c04_*|c05_*|c07_*|c08_*|c09_*) expected=error ;;
        *) expected=ok ;;
    esac
    if out=$("$compiler" -std="$std" -Wall -Wextra -fsyntax-only "$DIR/$f" 2>&1); then
        if [ "$expected" = error ]; then
            echo "$f: 反例意外通过" >&2
            exit 1
        fi
        printf '%-36s ok\n' "$f"
    else
        rc=$?
        case "$expected:$rc:$out" in
            error:1:*"$f:"*': error:'*)
                err=$(printf '%s\n' "$out" | sed -n '/: error: / { s/.*: error: //; p; q; }')
                printf '%-36s ERROR: %s\n' "$f" "$err" ;;
            *) printf '%s (exit=%s): %s\n' "$f" "$rc" "$out" >&2; exit "$rc" ;;
        esac
    fi
done
