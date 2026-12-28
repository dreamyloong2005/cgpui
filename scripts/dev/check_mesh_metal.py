"""Check one captured S3 Metal --wrong-target log, not the probe exit code or its origin."""
import argparse
from pathlib import Path
import sys

from mesh_evidence import verify


def check(log: str) -> None:
    verify(log, 'metal', surface='cocoa', wrong_target=True)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path, help='UTF-8 log file or - for stdin')
    args = parser.parse_args(argv)
    try:
        check(sys.stdin.read() if args.log == Path('-') else args.log.read_text(encoding='utf-8'))
    except (OSError, ValueError) as error:
        print(f'S3 Metal log rejected: {error}', file=sys.stderr)
        return 1
    print('S3 Metal log: complete ordered evidence')
    return 0


if __name__ == '__main__':
    sys.exit(main())
