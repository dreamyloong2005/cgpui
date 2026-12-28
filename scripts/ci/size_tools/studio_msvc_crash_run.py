"""Protocol for the opt-in, headless Dock probe only. No process attachment."""
import os
import re
import subprocess

from .studio_msvc_files import digest, write

NAME = 'studio_crash_probe'
ARM = '--controlled-exception'
KEY = 'CGPUI_STUDIO_CRASH_PROBE'
CODE = 0xe0475055


def parse(stdout, exit_code):
    match = re.fullmatch(rb'code=e0475055 rvas=([0-9a-f]{8}(?:,[0-9a-f]{8}){3,31})\n', stdout)
    if exit_code != CODE or not match:
        raise ValueError('Expected the probe exception code and a complete return-address record')
    frames = [int(item, 16) for item in match[1].split(b',')]
    if not all(frames) or len(frames) != len(set(frames)):
        raise ValueError('Unexpected zero or repeated probe return addresses')
    return frames


def observe(root, expected, *, enabled):
    if enabled is not True:
        raise ValueError('Explicit controlled-exception opt-in required')
    exe = root / 'bin' / (NAME + '.exe')
    results = []

    def check():
        if list(exe.parent.iterdir()) != [exe] or digest(exe) != expected:
            raise ValueError('Changed probe or unexpected files in the launch directory')

    def launch(name, args, value, code, output=b''):
        env = {k: v for k, v in os.environ.items() if not k.upper().startswith('CGPUI_')}
        if value is not None:
            env[KEY] = value
        check()
        child = subprocess.run([exe, *args], cwd=exe.parent, stdin=subprocess.DEVNULL,
                               capture_output=True, env=env, timeout=30)
        check()
        actual = child.returncode & 0xffffffff
        write(root / (name + '.stdout'), child.stdout)
        if child.stderr or actual != code or (output is not None and child.stdout != output):
            raise ValueError(f'Unexpected {name} result: exit {actual:#x}, stdout {len(child.stdout)} B, '
                             f'stderr {len(child.stderr)} B')
        results.append(dict(case=name, exit_code=actual, stdout=child.stdout.decode('ascii')))
        return child.stdout

    launch('normal', [], None, 0, b'dock=ok\n')
    launch('unknown', ['--invalid'], None, 2)
    launch('argument_only', [ARM], None, 3)
    launch('wrong_value', [ARM], '10', 3)
    launch('environment_only', [], '1', 0, b'dock=ok\n')
    data = launch('exception', [ARM], '1', CODE, output=None)
    return results, parse(data, results[-1]['exit_code'])
