"""Run S6 inline native callbacks on Vulkan, DX12 or hardware Metal."""
import argparse
import os
from pathlib import Path
import sys

from native_evidence import verify
from offscreen_backends import SURFACES
from offscreen_probe import run_native
from vulkan_probe import require_validation, run


def check(log: str, surface=None, allow_software=False) -> None:
    require_validation(log)
    lines = log.splitlines()
    # Two independent Vulkan devices. Loader stderr can precede buffered
    # probe stdout, so do not infer the device lifetime from interleaving.
    layer = 'Inserted device layer "VK_LAYER_KHRONOS_validation"'
    if sum(layer in line for line in lines) < 2:
        raise ValueError('Expected S6 validation layer activation for both devices')
    verify(log, 'vulkan', surface=surface, allow_software=allow_software)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('probe', type=Path)
    parser.add_argument('--backend', choices=SURFACES, default='vulkan')
    parser.add_argument('--surface', choices=('win32', 'x11', 'wayland', 'cocoa'))
    parser.add_argument('--allow-software', action='store_true')
    args = parser.parse_args(argv)
    if args.surface and args.surface not in SURFACES[args.backend]:
        parser.error('incompatible surface and backend')
    if args.backend == 'metal' and args.allow_software:
        parser.error('Metal requires hardware')
    arguments = ['--allow-software'] if args.allow_software else []
    policy = dict(surface=args.surface, allow_software=args.allow_software)
    if args.backend == 'vulkan':
        if not args.surface:
            surface = 'win32' if sys.platform == 'win32' else os.environ.get('CGPUI_LINUX_BACKEND')
            policy['surface'] = None if surface in ('', 'auto') else surface
        return run('S6', args.probe, arguments, lambda log: check(log, **policy))
    return run_native('S6', args, arguments, policy, verify)


if __name__ == '__main__':
    sys.exit(main())
