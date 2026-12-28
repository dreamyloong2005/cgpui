"""Review external Progress observations. No input injection, screen capture or hardware sign-off."""
import argparse
import json
from pathlib import Path
import sys

from physical_progress.report import review


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('session', type=Path, help='one device group and ordered action annotations (JSON)')
    parser.add_argument('--calibration', type=Path, required=True, help='matching common-clock record (JSON)')
    parser.add_argument('--trace', type=Path, required=True, help='labeled external samples (CSV)')
    parser.add_argument('--capture', type=Path, required=True, help='original external recording; hash only')
    parser.add_argument('--build', type=Path, required=True, help='tested lab_progress_optical binary; hash only')
    parser.add_argument('--native', type=Path, required=True, help='complete stdout of that interactive run')
    parser.add_argument('--output', type=Path, required=True, help='new review JSON, never overwritten')
    parser.add_argument('--require-50', action='store_true', help='require enough observations for percentiles')
    args = parser.parse_args(argv)
    try:
        if args.output.exists():
            raise FileExistsError(f'Refusing to overwrite {args.output}')
        paths = (args.session, args.calibration, args.trace, args.capture, args.build, args.native)
        if not all(p.is_file() for p in paths):
            raise ValueError('All six evidence files are required')
        report = review(*paths)
        with args.output.open('x', encoding='utf8') as stream:
            json.dump(report, stream, indent=2, allow_nan=False)
            stream.write('\n')
    except (ValueError, OSError) as error:
        print(f'Progress review failed: {error}', file=sys.stderr)
        return 2
    print('observed={observed} failed={failed} dropped={dropped} physical=unverified'.format(**report))
    if report['failed'] or report['dropped'] or (args.require_50 and not report['percentiles_us']):
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
