"""Compare two existing Component Lab size reports, without modifying either."""
import argparse
import json
from pathlib import Path
import sys

from size_tools.compare import compare


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('baseline', type=Path)
    parser.add_argument('candidate', type=Path)
    args = parser.parse_args(argv)
    try:
        result = compare(*(json.loads(path.read_text(encoding='utf-8-sig'))
                           for path in (args.baseline, args.candidate)))
    except (OSError, ValueError) as exc:
        print(f'Cannot compare size reports: {exc}', file=sys.stderr)
        return 2
    print(json.dumps(result, indent=2))
    return 1 if result['review'] else 0


if __name__ == '__main__':
    sys.exit(main())
