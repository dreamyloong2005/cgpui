"""Build and inspect four C8 consumers in one native macOS arm64 Release invocation."""
import argparse
import json
import subprocess
import sys

from check_media_macos import inventory
from size_tools import darwin_build
from size_tools.media_darwin import ENTRIES, ownership


def inspect_build(version, data, database, target):
    return darwin_build.inspect(version, data, database, target, entries=ENTRIES, inventory=inventory,
                                ownership=ownership, field='media_objects',
                                evidence='explicit-inputs-and-direct-imports')


def release(jobs):
    return darwin_build.release(ENTRIES, jobs, inspect_build)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('-j', '--jobs', type=int, choices=range(1, 9), default=2)
    args = parser.parse_args(argv)
    try:
        print(json.dumps(release(args.jobs), ensure_ascii=False, indent=2, sort_keys=True))
        return 0
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as error:
        print(f'Cannot verify macOS release inputs: {error}', file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
