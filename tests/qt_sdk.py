"""Compiler flags for standalone tests linked to the Qt SDK."""
import shlex
import subprocess


def system_includes(flags):
    # Qt 5.6's QVariant triggers -Wdeprecated-copy with recent GCC. Match
    # CMake's treatment of SDK paths without relaxing warnings in app code.
    result = []
    args = iter(flags)
    for arg in args:
        if arg == '-I':
            result.extend(('-isystem', next(args)))
        elif arg.startswith('-I'):
            result.extend(('-isystem', arg[2:]))
        else:
            result.append(arg)
    return result


def qt_flags(*modules):
    output = subprocess.check_output(['pkg-config', '--cflags', '--libs', *modules], text=True)
    return system_includes(shlex.split(output))
