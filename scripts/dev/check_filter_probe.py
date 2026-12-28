"""Run S2 on one native backend. Vulkan additionally requires synchronization validation."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

from filter_evidence import SURFACES, verify
from vulkan_probe import require_validation, run


def check(log: str, *, allow_software=False, surface=None) -> None:
    require_validation(log)
    verify(log, 'vulkan', allow_software=allow_software, surface=surface)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('probe', type=Path)
    parser.add_argument('--backend', choices=SURFACES, default='vulkan')
    parser.add_argument('--surface', choices=('win32', 'x11', 'wayland', 'cocoa'))
    parser.add_argument('--allow-software', action='store_true')
    args = parser.parse_args(argv)
    if args.surface and args.surface not in SURFACES[args.backend]:
        parser.error('incompatible surface and backend')
    if args.backend == 'metal' and args.allow_software:
        parser.error('Metal requires a hardware adapter')
    flags = ['--allow-software'] if args.allow_software else []
    policy = dict(allow_software=args.allow_software, surface=args.surface)
    if args.backend == 'vulkan':
        return run('S2', args.probe, flags, lambda log: check(log, **policy))
    try:
        command = [str(args.probe.resolve()), args.backend, *flags]
        result = subprocess.run(command, env=dict(os.environ, CGPUI_RENDERER=args.backend), timeout=60,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        print(result.stdout, end='')
        if result.returncode:
            raise ValueError(f'Probe exited with {result.returncode}')
        verify(result.stdout, args.backend, **policy)
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        print(f'S2 probe failed: {error}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
