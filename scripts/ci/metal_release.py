"""Verify eight Mach-O consumers, their explicit inputs and seven external MSL packages."""
import argparse
from contextlib import redirect_stdout
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys

import check_metal_consumers as payloads
from size_tools import darwin_build
from size_tools.metal_darwin import ENTRIES, ownership


def identity(path):
    if not path.is_file() or path.stat().st_size > 512 * 1024**2:
        raise ValueError(f'Expected a local shader package or executable: {path}')
    data = path.read_bytes()
    return dict(bytes=len(data), sha256=sha256(data).hexdigest())


def inspect_build(version, data, database, target, args):
    def inventory(directory):
        # Keep the existing stage-by-stage diagnostics off the JSON channel.
        options = [directory, *args.mesh, '--compute', *args.compute, '--graph', *args.graph, '--external']
        with redirect_stdout(sys.stderr):
            if payloads.main(list(map(str, options))) != 0:
                raise ValueError('Invalid Metal stage ownership or package')
        return {key: identity(directory / key) for key in ENTRIES}

    if set(ENTRIES) != payloads.CONSUMERS.keys() | {payloads.METAL_EXTERNAL_PROBE}:
        raise ValueError('Metal payload and link controls disagree')
    return darwin_build.inspect(version, data, database, target, entries=ENTRIES, inventory=inventory,
                                ownership=ownership, field='offscreen_objects',
                                evidence='explicit-inputs-and-metal-payloads')


def release(args):
    def packages():
        return {f'{kind}_{i}': identity(path) for kind in ('mesh', 'compute', 'graph')
                for i, path in enumerate(getattr(args, kind))}

    before = packages()
    payloads.programs(args)  # Reject a foreign target before invoking a long build.
    report = darwin_build.release(ENTRIES, args.jobs, lambda *a: inspect_build(*a, args))
    if packages() != before:
        raise ValueError('Shader packages changed during build')
    report['external'] = before
    return report


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('-j', '--jobs', type=int, choices=range(1, 9), default=2)
    parser.add_argument('--mesh', type=Path, required=True, nargs=2)
    parser.add_argument('--compute', type=Path, required=True, nargs=3)
    parser.add_argument('--graph', type=Path, required=True, nargs=2)
    args = parser.parse_args(argv)
    try:
        print(json.dumps(release(args), ensure_ascii=False, indent=2, sort_keys=True))
        return 0
    except (OSError, ValueError, TypeError, KeyError, OverflowError, subprocess.SubprocessError) as error:
        print(f'Cannot verify Metal release: {error}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
