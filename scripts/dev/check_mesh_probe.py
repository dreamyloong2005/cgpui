"""Run S3 with trusted packages on a native backend. Vulkan also requires synchronization validation."""
import sys

from mesh_evidence import verify
from offscreen_probe import parse_options, run_native
from vulkan_probe import require_validation, run


def check(log: str, *, allow_software=False, surface=None, wrong_target=False) -> None:
    require_validation(log)
    verify(log, 'vulkan', allow_software=allow_software, surface=surface, wrong_target=wrong_target)


def main(argv=None):
    args, arguments, policy = parse_options(argv, __doc__, ('tint', 'swap'))
    if args.backend == 'vulkan':
        return run('S3', args.probe, arguments, lambda log: check(log, **policy))
    return run_native('S3', args, arguments, policy, verify)


if __name__ == '__main__':
    sys.exit(main())
