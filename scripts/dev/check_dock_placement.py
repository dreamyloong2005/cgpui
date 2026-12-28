"""Opt in to four visible Dock placement probes. Not a physical input or display test."""
import argparse
from hashlib import file_digest
import os
from pathlib import Path
import subprocess
import sys

from dock_placement_events import BACKENDS, STATES, check


def digest(probe):
    with probe.open('rb') as stream:
        return file_digest(stream, 'sha256').hexdigest()


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('probe', type=Path, help='trusted lab_dock_placement executable')
    parser.add_argument('--backend', required=True, choices=('dx12', 'vulkan', 'metal'))
    args = parser.parse_args(argv)
    system = {'win32': 'win32', 'linux': 'x11', 'darwin': 'cocoa'}.get(sys.platform)
    if args.backend not in BACKENDS.get(system, ()):
        parser.error('Unsupported system and Dock backend combination')
    env = dict(os.environ, CGPUI_RENDERER=args.backend)
    if system == 'x11':
        env['CGPUI_LINUX_BACKEND'] = 'x11'
    try:
        probe = args.probe.resolve(strict=True)
        if not probe.is_file():
            raise ValueError('Expected a Dock placement executable')
        identity = digest(probe)
        adapter = None
        for state in STATES:
            command = [str(probe), args.backend, system, state]
            if digest(probe) != identity:
                raise ValueError('Dock placement executable changed before launch')
            # Preserve delimiters: text mode translates a stray CR into LF.
            result = subprocess.run(command, env=env, timeout=45, stdin=subprocess.DEVNULL,
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            try:
                if result.returncode:
                    raise ValueError(f'{state} exited with {result.returncode}')
                output = result.stdout.decode('utf-8')
                current = check(output, system, args.backend, state)
                if adapter is not None and adapter != current:
                    raise ValueError('Dock placement adapter changed between processes')
                if digest(probe) != identity:
                    raise ValueError('Dock placement executable changed during the batch')
            except (ValueError, OSError):
                print(result.stdout.decode('utf-8', errors='backslashreplace'), file=sys.stderr)
                raise
            adapter = current
            print(output.replace('\r\n', '\n'), end='', flush=True)
        print(f'dock.placement.batch sha256={identity}')
        print(f'dock.placement.batch ok system={system} backend={args.backend} states=4 physical=unverified')
        return 0
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        if isinstance(error, subprocess.TimeoutExpired) and error.output:
            print(error.output.decode('utf-8', errors='backslashreplace'), file=sys.stderr)
        print(f'Dock placement batch failed: {error}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8')
    sys.exit(main())
