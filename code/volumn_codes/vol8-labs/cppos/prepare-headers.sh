#!/usr/bin/env bash
# 只解出 RV64 裸机版 libstdc++ 的头文件，不安装或运行包里的交叉编译器。
set -euo pipefail

destination=${1:-"$HOME/cppos-lab/toolchain"}
archive=riscv64-elf-gcc-16.2.0-1-x86_64.pkg.tar.zst
checksum=0ed76778992149ce4be882462f0b9f340738a6607a730048af946e3bd7cf5630
relative=usr/riscv64-elf/include/c++/16.2.0
mkdir -p -- "$destination"
destination=$(realpath -- "$destination")

# 镜像只留当前版本，升级后从归档站取同一个包。只接受固定的校验值。
if [[ ! -f "$destination/$archive" ]]; then
    part=$(mktemp "$destination/$archive.XXXXXXXX")
    for mirror in https://mirrors.tuna.tsinghua.edu.cn/archlinux/extra/os/x86_64 \
                  https://archive.archlinux.org/packages/r/riscv64-elf-gcc; do
        if curl --proto '=https' --fail --location --connect-timeout 15 --retry 2 \
                --output "$part" "$mirror/$archive" &&
           printf '%s  %s\n' "$checksum" "$part" | sha256sum --check --status; then
            mv -nT -- "$part" "$destination/$archive"
            break
        fi
    done
fi
printf '%s  %s\n' "$checksum" "$destination/$archive" | sha256sum --check

tar --zstd --no-same-owner -xf "$destination/$archive" -C "$destination" -- "$relative"
test -f "$destination/$relative/memory"
test -f "$destination/$relative/riscv64-elf/rv64imac/lp64/bits/c++config.h"
printf 'export CPPOS_RV64_CXX_HEADERS=%q\n' "$destination/$relative"
