"""Run S4 with trusted packages on a native backend. Vulkan also requires synchronization validation."""
import os
import sys

from compute_evidence import verify
from offscreen_probe import parse_options, run_native
from vulkan_probe import require_validation, run


def check(log: str, surface=None, *, allow_software=False, wrong_target=False) -> None:
    require_validation(log)
    verify(log, 'vulkan', allow_software=allow_software, surface=surface, wrong_target=wrong_target)


def main(argv=None):
    args, arguments, policy = parse_options(argv, __doc__, ('count', 'weighted', 'bars'))
    if args.backend == 'vulkan':
        if not args.surface:
            surface = 'win32' if sys.platform == 'win32' else os.environ.get('CGPUI_LINUX_BACKEND')
            policy['surface'] = None if surface in ('', 'auto') else surface
        return run('S4', args.probe, arguments, lambda log: check(log, **policy))
    return run_native('S4', args, arguments, policy, verify)


if __name__ == '__main__':
    sys.exit(main())
