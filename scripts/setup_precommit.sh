#!/usr/bin/env bash

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
# 和 .github/.pre-commit-config.yaml 里的 hook 走同一个入口找 .venv 里的 python。
# run_python.mjs 在 Windows 上找 .venv/Scripts/python.exe，其他系统找 .venv/bin/python，
# 两边共用一份查找逻辑，路径以后变了也不会出现"脚本查一个、hook 用另一个"。
venv_python() {
    node "$PROJECT_ROOT/scripts/run_python.mjs" "$@"
}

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

if ! command -v node >/dev/null 2>&1; then
    echo -e "${RED}ERROR: 未找到 node。hook 通过 node scripts/run_python.mjs 调用 python，请安装 Node.js 之后再运行本脚本。${NC}"
    exit 1
fi

# update-translation-coverage 与 validate-frontmatter 两个 hook 都通过
# scripts/run_python.mjs 调用 .venv 里的 python，缺了它每次 git commit 都会失败，
# 所以在这里停下，避免"安装成功但提交永远失败"。
if ! venv_python -c 'import sys' >/dev/null 2>&1; then
    echo -e "${RED}ERROR: 未找到项目虚拟环境 .venv 里的 python${NC}"
    echo ""
    echo "hooks 里的 update-translation-coverage 与 validate-frontmatter 依赖它，"
    echo "缺失的话 hook 装上后每次 git commit 都会失败。创建办法："
    echo ""
    echo "  python3 -m venv .venv"
    echo "  .venv/bin/python -m pip install pyyaml"
    echo "  (Windows 上是 .venv\Scripts\python.exe)"
    echo ""
    exit 1
fi

# 缺 PyYAML 时 validate_frontmatter.py 读不到字段，会把每篇文档都报成
# Missing required fields，改到 documents/ 下 .md 的提交都会被 validate-frontmatter 拦下。
if ! venv_python -c 'import yaml' >/dev/null 2>&1; then
    echo -e "${RED}ERROR: .venv 里缺少 PyYAML${NC}"
    echo ""
    echo "缺它时 validate_frontmatter.py 会把每篇文档都报成缺少字段，"
    echo "改到 documents/ 下 .md 的提交都会被 validate-frontmatter 拦下。修复："
    echo ""
    echo "  .venv/bin/python -m pip install pyyaml"
    echo ""
    exit 1
fi

if ! command -v pre-commit >/dev/null 2>&1; then
    echo -e "${RED}ERROR: pre-commit is required.${NC}"
    echo ""
    echo "Install it first, for example:"
    echo "  Arch Linux:        sudo pacman -S pre-commit"
    echo "  Debian 12+:        sudo apt install pre-commit"
    echo "  Fedora:            sudo dnf install pre-commit"
    echo "  装了 pipx 的话:    pipx install pre-commit"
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

pre-commit install --config .github/.pre-commit-config.yaml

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
    echo "  - python: $(venv_python --version 2>&1) (项目 .venv)"
    echo "  - clang-format: $(clang-format --version 2>&1)"
fi

echo -e "${GREEN}PyYAML detected:${NC} frontmatter 校验完整可用"

echo ""
echo "What runs before each commit:"
echo "  - markdownlint/frontmatter/basic file checks from .github/.pre-commit-config.yaml"
echo "  - clang-format on staged C/C++ source and header files"
echo "  - scripts/coverage.py --update，用 .venv 里的 python 跑，更新 README.md 的翻译覆盖率"
echo ""
echo "Run manually (和提交时是同一套 hook，会就地改写文件):"
echo "  pre-commit run --config .github/.pre-commit-config.yaml                      # 只查已暂存文件"
echo "  pre-commit run --config .github/.pre-commit-config.yaml --files <文件...>     # 查指定文件"
echo ""
echo -e "${YELLOW}注意: 'pre-commit run --config .github/.pre-commit-config.yaml --all-files' 会对全仓 C/C++ 跑 clang-format -i，\n而 clang-format hook 用的是本机版本(language: system)，版本不同就会重排大量文件，别拿它当日常检查。${NC}"
echo ""
echo "Bypass only when necessary:"
echo "  git commit --no-verify -m 'message'"
