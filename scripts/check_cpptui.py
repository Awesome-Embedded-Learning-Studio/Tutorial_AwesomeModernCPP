"""Check CppTUI on Linux with C++23, Ninja and CTest 3.21 or newer."""

import os
from pathlib import Path
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET

KIT = Path(__file__).resolve().parents[1] / 'code/volumn_codes/vol8-labs/cpptui'


def run(*cmd, cwd=KIT, env=None, expected=0):
    result = subprocess.run(cmd, cwd=cwd, env=env, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True)
    if result.returncode != expected:
        raise SystemExit(f'{cwd}: {cmd} exited {result.returncode}, expected {expected}\n{result.stdout}')
    return result.stdout


def check_project(source, build, expected_failure=None):
    # Normalize absolute include paths across the otherwise identical exported trees.
    env = dict(os.environ, CCACHE_BASEDIR=str(source))
    run('cmake', '-S', source, '-B', build, '-G', 'Ninja', env=env)
    run('cmake', '--build', build, env=env)
    output = run('ctest', '--test-dir', build, '--no-tests=error', '--timeout', '60',
                 '--output-junit', 'tests.xml', '--output-on-failure',
                 expected=8 if expected_failure else 0)
    cases = ET.parse(build / 'tests.xml').findall('.//testcase')
    failures = [test.get('name') for test in cases if test.find('failure') is not None]
    expected = [expected_failure] if expected_failure else []
    if failures != expected or any(test.find('skipped') is not None for test in cases):
        raise SystemExit(f'{source}: expected only {expected} to fail and no skips\n{output}')
    return {test.get('name') for test in cases}


def compile_program(source, name, output=None):
    run(os.environ.get('CXX', 'g++'), '-std=c++23', f'{name}.cpp', '-o', output or name, cwd=source)


def check_lessons(work):
    for lesson in range(1, 54):
        source = work / f'lesson-{lesson:02}'
        run('cmake', f'-DLESSON={lesson}', f'-DOUT={source}', '-P', 'course/export.cmake')
        if lesson < 6:
            compile_program(source, 'main', 'tui')
            run('./tui', cwd=source)
            if lesson == 2:
                run('bash', 'observe.sh', cwd=source)
        else:
            check_project(source, source / 'build')
        if lesson == 52:
            compile_program(source, 'history_test')
            run('./history_test', cwd=source)
        if lesson == 53:
            # The course deliberately ships no viewer.hpp. Only the data preview runs.
            compile_program(source, 'tasks_test')
            run('./tasks_test', cwd=source, expected=77)
        print(f'Lesson {lesson:02} passed', flush=True)


def check_exercises(work):
    exports = work / 'checkpoints'
    run('cmake', f'-DOUT={exports}', '-P', 'checkpoints/export.cmake')
    for number in range(1, 25):
        step, = exports.glob(f'cp{number:02}-*')
        card = (step / 'TASK.md').read_text(encoding='utf-8')
        match = re.search(r'`([^`]+)` 应当失败', card)
        if not match:
            raise SystemExit(f'{step.name}: no expected failure in TASK.md')
        solution, practice = step / 'solution', step / 'practice'
        tests = check_project(solution, solution / 'build')
        if check_project(practice, practice / 'build', match[1]) != tests:
            raise SystemExit(f'{step.name}: practice and solution test names differ')
        print(f'{step.name}: solution passed, only {match[1]} failed in practice', flush=True)


if __name__ == '__main__':
    os.environ.setdefault('CMAKE_BUILD_PARALLEL_LEVEL', '2')
    with tempfile.TemporaryDirectory(prefix='cpptui-') as directory:
        work = Path(directory)
        tests = check_project(KIT, work / 'reference')
        print(f'Reference project: {len(tests)} tests passed', flush=True)
        check_lessons(work)
        check_exercises(work)
