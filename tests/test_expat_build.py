#!/usr/bin/env python3
"""Reproduce Linux feature-macro failure, then exercise the real CMake hook."""
import hashlib
import os
import pathlib
import shutil
import subprocess
import tempfile
import time

KIT = pathlib.Path(__file__).resolve().parents[1]
HOOK = KIT / 'expat-build.cmake'


def run(*args, ok=True):
    result = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, timeout=120)
    if ok and result.returncode:
        raise AssertionError(result.stdout)
    return result


def write(root, name, content):
    path = root / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content)


def snapshot(root):
    return {p.relative_to(root).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in root.rglob('*') if p.is_file()}


def configure(root, build, hook=None, ok=True):
    args = ['cmake', '-S', str(root), '-B', str(build), '-G', 'Ninja',
            '-DCMAKE_UNITY_BUILD=ON', '-DCMAKE_C_STANDARD=99',
            '-DCMAKE_C_EXTENSIONS=OFF', '-DCMAKE_BUILD_TYPE=Release']
    if hook is not None:
        args.append('-DCMAKE_PROJECT_atlasfish_sailfish_INCLUDE:FILEPATH=' + str(hook))
    return run(*args, ok=ok)


with tempfile.TemporaryDirectory(prefix='atlasfish-expat-fixture-') as tmp:
    work = pathlib.Path(tmp)
    root = work / 'source'
    root.mkdir()
    write(root, 'CMakeLists.txt', '''cmake_minimum_required(VERSION 3.16)
project(fixture C)
add_subdirectory(3party/expat/expat)
add_library(other STATIC other_a.c other_b.c)
add_subdirectory(sailfish)
''')
    write(root, '3party/expat/expat/CMakeLists.txt', '''add_library(expat STATIC xmlparse.c random_dev_urandom.c)
target_compile_options(expat PRIVATE -Werror=implicit-function-declaration)
''')
    # First file includes system headers before the entropy source can set POSIX.
    write(root, '3party/expat/expat/xmlparse.c', '''#include <stdlib.h>
#include <fcntl.h>
int fixture_parse(void) { return 0; }
''')
    write(root, '3party/expat/expat/random_dev_urandom.c', '''#if !defined(_POSIX_C_SOURCE) || _POSIX_C_SOURCE < 200809L
#define _POSIX_C_SOURCE 200809L
#endif
#include <fcntl.h>
#include <unistd.h>
int fixture_entropy(void) {
  int fd = open("/dev/urandom", O_RDONLY | O_CLOEXEC);
  if (fd < 0) return 1;
  int flags = fcntl(fd, F_GETFD);
  close(fd);
  return flags < 0 || !(flags & FD_CLOEXEC);
}
''')
    write(root, 'other_a.c', 'int other_a(void) { return 0; }\n')
    write(root, 'other_b.c', 'int other_b(void) { return 0; }\n')
    write(root, 'sailfish/CMakeLists.txt', '''project(atlasfish_sailfish C)
add_executable(atlasfish_sailfish main.c)
target_link_libraries(atlasfish_sailfish PRIVATE expat other)
''')
    write(root, 'sailfish/main.c', '''int fixture_parse(void); int fixture_entropy(void);
int other_a(void); int other_b(void);
int main(void) { return fixture_parse() || fixture_entropy() || other_a() || other_b(); }
''')
    original = snapshot(root)
    build = work / 'build'
    configure(root, build)
    failed = run('cmake', '--build', str(build), ok=False)
    assert failed.returncode and 'O_CLOEXEC' in failed.stdout, failed.stdout
    # Repair that same configured/partially built tree; do not delete its cache.
    configure(root, build, HOOK)
    run('cmake', '--build', str(build))
    run(str(build / 'sailfish/atlasfish_sailfish'))
    commands = run('ninja', '-C', str(build), '-t', 'commands', 'atlasfish_sailfish').stdout
    expat = [line for line in commands.splitlines() if '-c ' in line and 'expat.dir/' in line]
    assert len(expat) == 2 and all('/Unity/' not in line for line in expat), commands
    other = run('ninja', '-C', str(build), '-t', 'commands', 'other').stdout
    assert 'other.dir/Unity/' in other, other
    configure(root, build, HOOK)
    run('cmake', '--build', str(build))
    assert snapshot(root) == original, 'Build hook modified source bytes'
    # Also exercise a first configuration with the hook already supplied.
    fresh = work / 'fresh-build'
    configure(root, fresh, HOOK)
    run('cmake', '--build', str(fresh))
    run(str(fresh / 'sailfish/atlasfish_sailfish'))
    # ZIP extraction and docker cp can preserve a future mtime on the hook.
    # Reproduce the exact r3 regeneration error before exercising the SDK fix.
    future_hook = work / 'future-expat-build.cmake'
    shutil.copyfile(HOOK, future_hook)
    hook_hash = hashlib.sha256(future_hook.read_bytes()).hexdigest()
    future_ns = time.time_ns() + 86400 * 10**9
    os.utime(future_hook, ns=(future_ns, future_ns))
    skewed = work / 'future-build'
    configure(root, skewed, future_hook)
    failed = run('cmake', '--build', str(skewed), ok=False)
    assert failed.returncode and "manifest 'build.ninja' still dirty after 100 tries" in failed.stdout, failed.stdout
    # Same touch command and configure/build order as production, in the same
    # partially configured tree. No clock adjustment or cache deletion.
    run('touch', str(future_hook))
    assert hashlib.sha256(future_hook.read_bytes()).hexdigest() == hook_hash
    configure(root, skewed, future_hook)
    fixed = run('cmake', '--build', str(skewed))
    assert 'Re-running CMake' not in fixed.stdout, fixed.stdout
    run(str(skewed / 'sailfish/atlasfish_sailfish'))
    unchanged = run('cmake', '--build', str(skewed))
    assert 'no work to do' in unchanged.stdout and 'Re-running CMake' not in unchanged.stdout
    assert snapshot(root) == original, 'Clock-skew recovery modified source bytes'
    # Missing or differently located target must fail instead of silently skipping.
    missing = work / 'missing'
    write(missing, 'CMakeLists.txt', '''cmake_minimum_required(VERSION 3.16)
project(atlasfish_sailfish C)
''')
    result = configure(missing, work / 'missing-build', HOOK, ok=False)
    assert result.returncode and 'expected bundled Expat target is missing' in result.stdout
    moved = work / 'moved'
    shutil.copytree(root, moved)
    (moved / '3party/expat/expat').rename(moved / 'unexpected-expat')
    top = moved / 'CMakeLists.txt'
    top.write_text(top.read_text().replace('3party/expat/expat', 'unexpected-expat'))
    result = configure(moved, work / 'moved-build', HOOK, ok=False)
    assert result.returncode and 'unexpected Expat target source directory' in result.stdout

print('Expat C99/unity failure reproduced; fresh and resumed hook builds, executable, '
      'other-target unity, repeat configuration, unchanged source and target guards; '
      '100-rerun future-timestamp failure reproduced and repaired with stable rebuild: PASS')
