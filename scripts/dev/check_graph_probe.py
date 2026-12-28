"""Run S5 on one backend with either matching packages or a single wrong-target dependency."""
import argparse
import os
from pathlib import Path
import sys

from graph_evidence import verify
from offscreen_backends import SURFACES
from offscreen_probe import run_native
from vulkan_probe import require_validation, run


def check(log: str, surface=None, allow_software=False, *, reject_target=None) -> None:
    require_validation(log)
    verify(log, 'vulkan', surface=surface, allow_software=allow_software, reject_target=reject_target)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('probe', type=Path)
    parser.add_argument('bars', type=Path)
    parser.add_argument('tint', type=Path)
    parser.add_argument('copy', type=Path)
    parser.add_argument('swap', type=Path)
    parser.add_argument('--backend', choices=SURFACES, default='vulkan')
    parser.add_argument('--surface', choices=('win32', 'x11', 'wayland', 'cocoa'))
    parser.add_argument('--allow-software', action='store_true')
    parser.add_argument('--reject-target', choices=('S3', 'S4', 'S5'),
                        help='supply only tint (S3), bars (S4) or copy (S5) for a different backend')
    args = parser.parse_args(argv)
    if args.surface and args.surface not in SURFACES[args.backend]:
        parser.error('incompatible surface and backend')
    if args.backend == 'metal' and args.allow_software:
        parser.error('Metal requires hardware')
    arguments = [str(path.resolve()) for path in (args.bars, args.tint, args.copy, args.swap)]
    if args.reject_target:
        arguments.append('--reject-target')
    if args.allow_software:
        arguments.append('--allow-software')
    policy = dict(surface=args.surface, allow_software=args.allow_software, reject_target=args.reject_target)
    if args.backend == 'vulkan':
        if not args.surface:
            surface = 'win32' if sys.platform == 'win32' else os.environ.get('CGPUI_LINUX_BACKEND')
            policy['surface'] = None if surface in ('', 'auto') else surface
        return run('S5', args.probe, arguments, lambda log: check(log, **policy))
    return run_native('S5', args, arguments, policy, verify)


if __name__ == '__main__':
    sys.exit(main())
