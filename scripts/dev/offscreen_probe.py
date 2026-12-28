"""Common S3/S4 trusted-package options and non-Vulkan process dispatch."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

from offscreen_backends import SURFACES


def parse_options(argv, description, programs):
    parser = argparse.ArgumentParser(description=description, allow_abbrev=False)
    parser.add_argument('probe', type=Path)
    for program in programs:
        parser.add_argument(program, type=Path)
    parser.add_argument('--backend', choices=SURFACES, default='vulkan')
    parser.add_argument('--surface', choices=('win32', 'x11', 'wayland', 'cocoa'))
    parser.add_argument('--allow-software', action='store_true')
    parser.add_argument('--wrong-target', type=Path)
    args = parser.parse_args(argv)
    if args.surface and args.surface not in SURFACES[args.backend]:
        parser.error('incompatible surface and backend')
    if args.backend == 'metal' and (args.allow_software or not args.wrong_target):
        parser.error('Metal requires hardware and --wrong-target')
    arguments = [str(getattr(args, program).resolve()) for program in programs]
    if args.allow_software:
        arguments.append('--allow-software')
    if args.wrong_target:
        arguments.extend(['--wrong-target', str(args.wrong_target.resolve())])
    policy = dict(allow_software=args.allow_software, surface=args.surface, wrong_target=bool(args.wrong_target))
    return args, arguments, policy


def run_native(label, args, arguments, policy, verify):
    if args.backend not in ('dx12', 'metal'):
        raise ValueError('Vulkan requires the synchronization validation runner')
    env = dict(os.environ, CGPUI_RENDERER=args.backend)
    if args.backend == 'metal':
        env['MTL_DEBUG_LAYER'] = '1'
    try:
        command = [str(args.probe.resolve()), args.backend, *arguments]
        result = subprocess.run(command, env=env, timeout=60, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True, errors='replace')
        print(result.stdout, end='')
        if result.returncode:
            raise ValueError(f'Probe exited with {result.returncode}')
        verify(result.stdout, args.backend, **policy)
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        print(f'{label} probe failed: {error}', file=sys.stderr)
        return 1
    return 0
