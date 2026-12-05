#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
VENV_PYTHON="$PROJECT_ROOT/.venv/bin/python"

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

echo "=============================="
echo " Pre-commit Hook Setup"
echo "=============================="
echo ""

if ! git -C "$PROJECT_ROOT" rev-parse --git-dir >/dev/null 2>&1; then
    echo -e "${RED}ERROR: not inside a Git repository.${NC}"
    exit 1
fi

# update-translation-coverage 与 validate-frontmatter 两个 hook 都通过
# scripts/run_python.mjs 调用 .venv/bin/python，缺了它每次 git commit 都会失败，
# 所以先挡住，避免"安装成功但提交永远失败"。
if [ ! -x "$VENV_PYTHON" ]; then
    echo -e "${RED}ERROR: 未找到项目虚拟环境 .venv/bin/python${NC}"
    echo ""
    echo "hooks 里的 update-translation-coverage 与 validate-frontmatter 依赖它，"
    echo "缺失的话 hook 装上后每次 git commit 都会失败。先创建："
    echo ""
    echo "  python3 -m venv .venv"
    echo "  .venv/bin/python -m pip install pyyaml"
    echo ""
    exit 1
fi

if ! command -v pre-commit >/dev/null 2>&1; then
    echo -e "${RED}ERROR: pre-commit is required.${NC}"
    echo ""
    echo "Install it first, for example:"
    echo "  # Arch Linux:   sudo pacman -S pre-commit"
    echo "  # 其他发行版:    pipx install pre-commit"
    echo ""
    echo "不要用 'python3 -m pip install --user'：Arch / Fedora / Debian 12+ 等"
    echo "启用 PEP 668 的系统会直接报 externally-managed-environment。"
    exit 1
fi

cd "$PROJECT_ROOT"

current_hooks_path="$(git -C "$PROJECT_ROOT" config --get core.hooksPath || true)"
if [ -n "$current_hooks_path" ]; then
    echo -e "${YELLOW}Removing core.hooksPath=$current_hooks_path so .git/hooks/pre-commit is used.${NC}"
    git -C "$PROJECT_ROOT" config --unset core.hooksPath
fi

pre-commit install --config "$PROJECT_ROOT/.pre-commit-config.yaml"

echo ""
echo -e "${GREEN}Installed pre-commit hooks.${NC}"
echo ""

missing_tools=()
if ! command -v clang-format >/dev/null 2>&1; then
    missing_tools+=("clang-format")
fi

if [ "${#missing_tools[@]}" -gt 0 ]; then
    echo -e "${YELLOW}Missing hook tools:${NC}"
    printf '  - %s\n' "${missing_tools[@]}"
    echo ""
    echo "Install them before committing C/C++ files that need the corresponding checks."
else
    echo -e "${GREEN}Hook tools detected:${NC}"
    echo "  - python: $("$VENV_PYTHON" --version 2>&1) (项目 .venv)"
    echo "  - clang-format: $(clang-format --version 2>&1)"
fi

# PyYAML: frontmatter 校验需要(缺失时 validate_frontmatter.py 会降级,只查边界不查字段内容)
if "$VENV_PYTHON" -c "import yaml" >/dev/null 2>&1; then
    echo -e "${GREEN}PyYAML detected:${NC} frontmatter 校验完整可用"
else
    echo -e "${RED}.venv 中缺少 PyYAML — frontmatter 校验将降级(不查字段内容)。${NC}"
    echo "  修复:  .venv/bin/python -m pip install pyyaml"
fi

echo ""
echo "What runs before each commit:"
echo "  - markdownlint/frontmatter/basic file checks from .pre-commit-config.yaml"
echo "  - clang-format on staged C/C++ source and header files"
echo "  - .venv/bin/python scripts/coverage.py --update"
echo ""
echo "Run manually (只检查改动过的文件):"
echo "  pre-commit run --files <改动过的文件>"
echo ""
echo -e "${YELLOW}注意: 'pre-commit run --all-files' 会对全仓 C/C++ 跑 clang-format -i，\n而 clang-format hook 不锁版本，不同版本会重排大量文件，别拿它「顺便检查一下」。${NC}"
echo ""
echo "Bypass only when necessary:"
echo "  git commit --no-verify -m 'message'"
