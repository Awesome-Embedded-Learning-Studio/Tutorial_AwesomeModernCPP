#!/usr/bin/env python3
"""
Build Examples — compile all CMake projects under code/

Discovers and builds CMake projects, separating host and STM32 targets.

Usage:
    python3 scripts/build_examples.py --host
    python3 scripts/build_examples.py --stm32
    python3 scripts/build_examples.py --all
"""

import argparse
import os
import shutil
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor, as_completed
from dataclasses import dataclass
from pathlib import Path

# Windows 控制台默认代码页(cp936/cp1252)不是 UTF-8,本脚本输出含中文
# (skip 名单理由等),不在入口处强制 UTF-8 会在第一次 print 中文时炸
# UnicodeEncodeError('charmap' codec)。必须在任何输出之前执行。
if sys.platform == 'win32' and sys.stdout.encoding.lower() not in ('utf-8', 'utf8'):
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    sys.stderr.reconfigure(encoding='utf-8', errors='replace')

# --msvc 开关(由 main() 设置):configure 时显式指定 cl 编译器
FORCE_MSVC = False

# 单工程超时(秒)。configure 原为 120s:CPM/FetchContent 工程的 configure 期含
# 依赖下载 + 第三方库自身的 CMake 配置(Catch2 是 20+ target 的大工程),Windows CI
# 多工程并发争抢 CPU 时 120s 不够,曾把 chrome_design 误杀(#218),放宽到 300s。
CONFIGURE_TIMEOUT_S = 300
BUILD_TIMEOUT_S = 300
CTEST_TIMEOUT_S = 180

# 独立工作流负责的实验：相对 vol8-labs 的目录及需要跳过它的构建模式。
ALL_TARGETS = {'host', 'stm32', 'all'}
DEDICATED_LABS = {
    'cpptui': ALL_TARGETS,
    'ai/tiny_ml': ALL_TARGETS,
    'cppos': {'host'},  # 保留 --all 对 RV64 工程的发现行为。
}


@dataclass
class BuildResult:
    path: Path
    success: bool
    duration: float
    output: str


# MSVC(Windows)线上已知不兼容、显式跳过的工程,key 为相对 code/ 的 POSIX 路径。
# 判定标准:工程依赖 POSIX 专属 API(epoll/socket/mmap)或 GCC 专属工具链特性,
# 属"平台性示例"——条件编译大改会偏离教学原意,显式跳过并在输出里注明原因。
# 仅 Windows 线生效,Ubuntu(gcc)线不受影响。
MSVC_SKIP_PROJECTS = {
    'volumn_codes/vol8/networking/00-traditional-socket':
        'POSIX socket API,教学即 POSIX 网络',
    'volumn_codes/vol8/networking/01-modern-socket':
        'POSIX socket API,教学即 POSIX 网络',
    'volumn_codes/vol8-labs/lab0-mini-reactor':
        'epoll/eventfd,Linux reactor 教学专属',
    'volumn_codes/vol10/cppcon/2025/02-some-assembly-required':
        'ARM32/GCC 内联汇编教学,MSVC 无对应',
}

# Windows 两线(MSVC 与 mingw)共用的前缀级平台性跳过:按目录前缀匹配。
# 系统编程子卷的 Linux 侧存档是 POSIX 专属教学(fork/mmap/epoll/termios 一类),
# 思维基石的公共工具落在 POSIX fd 上,与 networking 的 socket 同属"平台性示例"。
# Ubuntu 线不受影响(同平台本就能编)。
WINDOWS_PREFIX_SKIP = [
    ('volumn_codes/vol8/systems-programming/linux/',
     'POSIX 专属教学存档(fd/fork/epoll/termios),Windows 线跳过'),
    ('volumn_codes/vol8/systems-programming/thinking/',
     '公共工具落在 POSIX fd 上,Windows 线跳过'),
]


def is_stm32_project(cmake_path: Path) -> bool:
    """Detect STM32 cross-compile project by reading CMakeLists.txt."""
    try:
        content = cmake_path.read_text(encoding='utf-8', errors='ignore')
    except Exception:
        return False
    indicators = [
        'CMAKE_SYSTEM_NAME      Generic',
        'CMAKE_SYSTEM_NAME Generic',
        'arm-none-eabi-gcc',
        'arm-none-eabi-g++',
        'cortex-m',
    ]
    if any(ind in content for ind in indicators):
        return True
    # 独立 toolchain 文件范式:交叉编译特征全在共享的 toolchain-*.cmake 里,
    # CMakeLists 本体平台无关。这种工程靠路径识别——
    # STM32 线的目录名本身就是意图。
    return any('stm32' in part.lower() for part in cmake_path.parts)


def has_parent_cmake(project_dir: Path, code_root: Path) -> bool:
    """Check if this project is a subdirectory of another CMake project."""
    parent = project_dir.parent
    while parent != code_root and parent != parent.parent:
        parent_cmake = parent / 'CMakeLists.txt'
        if parent_cmake.exists():
            # Check if the parent adds this as a subdirectory
            try:
                content = parent_cmake.read_text(encoding='utf-8', errors='ignore')
                dirname = project_dir.name
                if f'add_subdirectory({dirname})' in content or f'add_subdirectory({dirname} ' in content:
                    return True
            except Exception:
                pass
        parent = parent.parent
    return False


def discover_projects(code_root: Path, target: str) -> list[Path]:
    """Discover top-level CMake projects.

    Args:
        target: 'host', 'stm32', or 'all'
    """
    projects = []
    labs = code_root / 'volumn_codes' / 'vol8-labs'
    excluded = {labs / lab for lab, targets in DEDICATED_LABS.items() if target in targets}
    for cmake_file in sorted(code_root.rglob('CMakeLists.txt')):
        if any(parent in excluded for parent in cmake_file.parents):
            continue

        # Skip build directories(_build_ci 是本脚本的构建目录,FetchContent 的
        # _deps/catch2-subbuild 里也有 CMakeLists.txt,不排除会被当成独立工程)
        if any(p == 'build' or p.startswith('_build') for p in cmake_file.parts) \
                or '.cache' in cmake_file.parts:
            continue

        # vol5-labs 练习手册特殊结构:
        #   templates/ 是空实现骨架(给初学者拷贝,不该 CI build);
        #   examples/ 是 standalone 参考实现(由顶层 vol5-labs/CMakeLists.txt 统一 add_subdirectory)。
        # 跳过这两类 standalone CMakeLists, 只 build 顶层 vol5-labs/(它编译已完成的 example)。
        if 'vol5-labs' in cmake_file.parts and ('templates' in cmake_file.parts or 'examples' in cmake_file.parts):
            continue

        project_dir = cmake_file.parent

        # Skip projects that are subdirectories of other CMake projects
        if has_parent_cmake(project_dir, code_root):
            continue

        is_stm32 = is_stm32_project(cmake_file)

        if target == 'host' and not is_stm32:
            projects.append(project_dir)
        elif target == 'stm32' and is_stm32:
            projects.append(project_dir)
        elif target == 'all':
            projects.append(project_dir)

    return projects


def find_toolchain_file(project_dir: Path):
    """向上找共享的 toolchain*.cmake(到 code/ 根为止)。

    独立 toolchain 文件范式的工程交叉编译器全在
    toolchain-*.cmake 里,configure 时必须以 -DCMAKE_TOOLCHAIN_FILE 传入;
    内联工具链的工程祖先链上没有该文件,不受影响。
    """
    d = project_dir.resolve()
    for _ in range(4):
        for cand in sorted(d.glob('toolchain*.cmake')):
            return cand
        if d.name == 'code' or d.parent == d:
            return None
        d = d.parent
    return None


def find_cache_launcher(requested: str | None = None) -> str | None:
    """Resolve an explicit launcher or auto-detect a cache for the toolchain."""
    if requested is not None:
        launcher = shutil.which(requested)
        if launcher is None:
            raise ValueError(f'Compiler cache launcher not found: {requested}')
        return Path(launcher).resolve().as_posix()
    candidates = ('sccache',) if FORCE_MSVC else ('ccache', 'sccache')
    for candidate in candidates:
        if launcher := shutil.which(candidate):
            return Path(launcher).resolve().as_posix()
    return None


def timeout_output(exc: subprocess.TimeoutExpired) -> str:
    """Keep partial output; TimeoutExpired may contain bytes even with text=True."""
    return '\n'.join(
        stream.decode('utf-8', errors='replace') if isinstance(stream, bytes) else stream
        for stream in (exc.stdout, exc.stderr) if stream
    )


def build_project(project_dir: Path, cache_launcher: str | None = None) -> BuildResult:
    """Build a single CMake project."""
    build_dir = project_dir / '_build_ci'

    # Clean previous build artifacts(ignore_errors:Windows 上残留进程占用文件时
    # 不让清理失败炸掉整个构建,CMake 会覆盖式重配)
    if build_dir.exists():
        shutil.rmtree(build_dir, ignore_errors=True)

    start = time.time()
    all_output = []

    # Configure
    configure_cmd = ['cmake', '-B', str(build_dir), '-G', 'Ninja']
    # launcher 在主线程解析为绝对路径,避免 CI 的 PATH 变化或其他缓存工具抢占。
    if cache_launcher:
        configure_cmd.append(f'-DCMAKE_C_COMPILER_LAUNCHER={cache_launcher}')
        configure_cmd.append(f'-DCMAKE_CXX_COMPILER_LAUNCHER={cache_launcher}')
    # --msvc:显式选 cl。Windows 上若 PATH 里有 mingw/MSYS 的 g++,CMake 默认
    # 探测会抢先命中它;显式 cl 才能保证 MSVC 线名副其实(需在 VS 开发者环境下运行)。
    # Release:MSVC 无 build type 时按 Debug 走,默认 /RTC1 与示例的 /O2 冲突(D8016);
    # 基准类示例的语义本来就是优化构建,与 GCC 线手动 -O2 的意图一致。
    if FORCE_MSVC:
        configure_cmd.append('-DCMAKE_CXX_COMPILER=cl')
        configure_cmd.append('-DCMAKE_BUILD_TYPE=Release')
        # CMake >= 3.25:即使子工程强制 Debug,也使用 /Z7 将调试信息写入
        # 各自的对象文件,避免 sccache + /Zi 共享编译 PDB 引发 C1041。
        # DEFAULT 变量用于外部为旧 cmake_minimum_required 工程启用策略。
        configure_cmd.append('-DCMAKE_POLICY_DEFAULT_CMP0141=NEW')
        configure_cmd.append(
            '-DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT='
            '$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>')
    toolchain = find_toolchain_file(project_dir)
    if toolchain:
        configure_cmd.append(f'-DCMAKE_TOOLCHAIN_FILE={toolchain}')
    try:
        result = subprocess.run(
            configure_cmd,
            cwd=str(project_dir),
            capture_output=True,
            text=True,
            encoding='utf-8',
            errors='replace',
            timeout=CONFIGURE_TIMEOUT_S,
        )
        all_output.append(result.stdout)
        all_output.append(result.stderr)
        if result.returncode != 0:
            return BuildResult(
                path=project_dir,
                success=False,
                duration=time.time() - start,
                output='\n'.join(all_output),
            )
    except subprocess.TimeoutExpired as exc:
        all_output.append(timeout_output(exc))
        all_output.append(f'Configure timed out ({CONFIGURE_TIMEOUT_S}s)')
        return BuildResult(
            path=project_dir,
            success=False,
            duration=time.time() - start,
            output='\n'.join(all_output),
        )
    except FileNotFoundError:
        return BuildResult(
            path=project_dir,
            success=False,
            duration=time.time() - start,
            output='cmake or ninja not found. Install: apt install cmake ninja-build',
        )

    # Build
    build_cmd = ['cmake', '--build', str(build_dir)]
    try:
        result = subprocess.run(
            build_cmd,
            cwd=str(project_dir),
            capture_output=True,
            text=True,
            encoding='utf-8',
            errors='replace',
            timeout=BUILD_TIMEOUT_S,
        )
        all_output.append(result.stdout)
        all_output.append(result.stderr)
        success = result.returncode == 0
    except subprocess.TimeoutExpired as exc:
        success = False
        all_output.append(timeout_output(exc))
        all_output.append(f'Build timed out ({BUILD_TIMEOUT_S}s)')

    # 跑测试(仅当工程配了 CTest: build_dir 里有 CTestTestfile.cmake)。
    # 没配 CTest 的工程(大多数纯示例)直接跳过, 不算失败。
    if success and (build_dir / 'CTestTestfile.cmake').exists():
        ctest_cmd = ['ctest', '--test-dir', str(build_dir),
                     '--output-on-failure', '--timeout', '60']
        try:
            ct = subprocess.run(ctest_cmd, cwd=str(project_dir),
                                capture_output=True, text=True, encoding='utf-8', errors='replace',
                                timeout=CTEST_TIMEOUT_S)
            all_output.append('--- ctest ---')
            all_output.append(ct.stdout)
            all_output.append(ct.stderr)
            if ct.returncode != 0:
                success = False
        except subprocess.TimeoutExpired as exc:
            all_output.append('--- ctest ---')
            all_output.append(timeout_output(exc))
            all_output.append(f'ctest timed out ({CTEST_TIMEOUT_S}s)')
            success = False
        except FileNotFoundError:
            pass  # 环境没 ctest, 跳过

    duration = time.time() - start

    # Cleanup build dir
    if build_dir.exists():
        shutil.rmtree(build_dir, ignore_errors=True)

    return BuildResult(
        path=project_dir,
        success=success,
        duration=duration,
        output='\n'.join(all_output),
    )


def print_results(results: list[BuildResult], code_root: Path) -> None:
    """Print build results summary."""
    in_ci = os.environ.get('CI') is not None
    passed = [r for r in results if r.success]
    failed = [r for r in results if not r.success]

    print(flush=True)
    print("=" * 60, flush=True)
    print("Build Results", flush=True)
    print("=" * 60, flush=True)

    for r in results:
        status = "PASS" if r.success else "FAIL"
        rel = r.path.relative_to(code_root)
        print(f"  [{status}] {rel} - {r.duration:.1f}s", flush=True)

    print(flush=True)
    print(f"Total: {len(results)} | Passed: {len(passed)} | Failed: {len(failed)}", flush=True)

    # Print detailed output for all builds, grouped in CI
    for r in results:
        if not r.output.strip():
            continue
        rel = r.path.relative_to(code_root)
        status = "PASS" if r.success else "FAIL"
        if in_ci:
            print(f"\n::group::[{status}] {rel}", flush=True)
        else:
            print(f"\n--- [{status}] {rel} ---", flush=True)

        if r.success:
            # Passing builds: show last 5 lines (configure + build summary)
            lines = r.output.strip().split('\n')
            for line in lines[-5:]:
                print(f"  {line}", flush=True)
        else:
            # CI 与超时保留完整上下文,避免筛选 error: 后丢掉编译命令或超时原因。
            lines = r.output.strip().split('\n')
            error_lines = [l for l in lines if 'error:' in l.lower()]
            if in_ci or 'timed out (' in r.output:
                for line in lines:
                    print(f"  {line}", flush=True)
            elif error_lines:
                for line in error_lines:
                    print(f"  {line}", flush=True)
            else:
                for line in lines[-20:]:
                    print(f"  {line}", flush=True)

        if in_ci:
            print("::endgroup::", flush=True)

    print(flush=True)
    if failed:
        print(f"FAILED: {len(failed)} build(s) failed", flush=True)
    else:
        print("All builds passed!", flush=True)


def main():
    parser = argparse.ArgumentParser(
        description='Build CMake projects under code/')
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument('--host', action='store_true',
                       help='Build host examples only')
    group.add_argument('--stm32', action='store_true',
                       help='Build STM32 cross-compile projects only')
    group.add_argument('--all', action='store_true',
                       help='Build all projects')
    parser.add_argument('--shard', type=int, nargs=2, metavar=('INDEX', 'COUNT'),
                        help='Build one 1-based shard after platform filtering')
    parser.add_argument('--discover', action='store_true',
                        help='Only list discovered projects, do not build')
    parser.add_argument('--msvc', action='store_true',
                        help='Configure with MSVC cl explicitly (run from a VS '
                             'developer environment; also enables the MSVC skip list)')
    parser.add_argument('--cache-launcher', metavar='EXECUTABLE',
                        help='Require this compiler cache executable (name or path); '
                             'otherwise auto-detect, using sccache for --msvc')
    parser.add_argument('-j', '--jobs', type=int, default=os.cpu_count(),
                        help=f'Max concurrent builds (default: {os.cpu_count()})')
    args = parser.parse_args()

    global FORCE_MSVC
    FORCE_MSVC = args.msvc

    script_dir = Path(__file__).parent
    project_root = script_dir.parent
    code_root = project_root / 'code'

    if not code_root.exists():
        print(f"Error: code/ directory not found: {code_root}")
        sys.exit(1)

    target = 'host' if args.host else 'stm32' if args.stm32 else 'all'
    projects = discover_projects(code_root, target)

    # Windows 两线(MSVC 与 mingw):过滤平台性工程
    if sys.platform == 'win32' or args.msvc:
        def skip_reason(p: Path) -> str | None:
            rel = p.relative_to(code_root).as_posix()
            exact = MSVC_SKIP_PROJECTS.get(rel)
            if exact:
                return exact
            for prefix, reason in WINDOWS_PREFIX_SKIP:
                if rel.startswith(prefix):
                    return reason
            return None

        skipped = [(p, skip_reason(p)) for p in projects if skip_reason(p)]
        projects = [p for p in projects if not skip_reason(p)]
        if skipped:
            print(f"Windows skip list: {len(skipped)} project(s)", flush=True)
            for p, reason in skipped:
                print(f"  [SKIP] {p.relative_to(code_root).as_posix()} - {reason}", flush=True)
            print(flush=True)

    if args.shard:
        index, count = args.shard
        if not 1 <= index <= count:
            parser.error('expected 1 <= INDEX <= COUNT')
        # Interleave sorted paths so adjacent expensive examples run on different runners.
        projects = projects[index - 1::count]
        if not projects:
            parser.error('empty project shard')

    if not projects:
        print(f"No {target} projects found under {code_root}")
        sys.exit(0)

    print(f"Discovered {len(projects)} {target} project(s):", flush=True)
    for p in projects:
        print(f"  {p.relative_to(code_root)}", flush=True)

    if args.discover:
        sys.exit(0)

    try:
        cache_launcher = find_cache_launcher(args.cache_launcher)
    except ValueError as exc:
        parser.error(str(exc))
    print(f"Compiler cache launcher: {cache_launcher or 'disabled (not found)'}",
          flush=True)

    print()
    print(f"Building {len(projects)} project(s) with {args.jobs} worker(s)...", flush=True)
    print(flush=True)

    results_map: dict[Path, BuildResult] = {}
    with ThreadPoolExecutor(max_workers=args.jobs) as executor:
        futures = {
            executor.submit(build_project, p, cache_launcher): p for p in projects
        }
        done_count = 0
        for future in as_completed(futures):
            done_count += 1
            result = future.result()
            rel = result.path.relative_to(code_root)
            status = "OK" if result.success else "FAILED"
            print(f"[{done_count}/{len(projects)}] {rel}: {status} ({result.duration:.1f}s)", flush=True)
            results_map[futures[future]] = result

    results = [results_map[p] for p in projects]
    print_results(results, code_root)
    sys.exit(1 if any(not r.success for r in results) else 0)


if __name__ == '__main__':
    main()
