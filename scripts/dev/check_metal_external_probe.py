"""Run one S6 macOS Metal image publication or independent producer queue probe."""
import argparse
from pathlib import Path
import re
import sys

from external_image_events import rejected, sample
from external_queue_events import PASSED, cycle
from offscreen_evidence import verify_records
from offscreen_probe import run_native


def publication():
    return (
        *rejected('cold-cache'), sample(0), sample(37), *rejected('foreign', 'hot-cache', 'alias'),
        sample(0), sample(0), sample(0), sample(37, scale=2), sample(37),
        r'external\.signal delayed=3 imports=1 uploads=1',
        sample(0, scale=2, visible=0), sample(58), *rejected('extent', 'format', 'sync', 'lease'), sample(0),
        r'external\.registry first=([1-9][0-9]{0,19}) second=\1',
        sample(66, width=48, scale=2), r'external\.uncaptured frames=12',
        sample(90, width=48), sample(0, width=48), sample(0), r'external\.exit live=0',
        r'external\.retirement created=23 retired=23 recorded=18 errors=0',
    )


def check(log: str, backend='metal', *, queue=False) -> None:
    if backend != 'metal':
        raise ValueError('S6 external Metal evidence required')
    # No Vulkan loader chatter is expected. Permit the debug layer's startup
    # message, but never discard unrelated diagnostics or a second probe run.
    banner = (r'(?:\d{4}-\d\d-\d\d [\d:.+-]+ lab_metal_external_probe\[\d+:\d+\] )?'
              r'Metal API Validation Enabled')
    for line in log.splitlines():
        if not line.startswith(('surface=', 'external.', 'scene3d.external:')) and not re.fullmatch(banner, line):
            raise ValueError(f'Unexpected S6 Metal output: {line!r}')
    if queue:
        body = cycle()
        completion = (r'external\.completion frames=2 images=2 uncaptured_frames=1 '
                      r'uncaptured_images=1 failed=0 pending=0 ok=1')
        passed = PASSED
    else:
        body = publication()
        completion = (r'external\.completion frames=20 images=20 uncaptured_frames=14 '
                      r'uncaptured_images=14 failed=0 pending=0 ok=1')
        passed = r'scene3d\.external: Dock, publication, rejection and retirement passed'
    verify_records(log, 'S6', ('external', 'scene3d'), (*body, completion, passed),
                   backend, surface='cocoa', allow_software=False)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('probe', type=Path)
    parser.add_argument('--queue', action='store_true', help='run the independent producer queue only')
    parser.set_defaults(backend='metal')
    args = parser.parse_args(argv)
    if sys.platform != 'darwin':
        parser.error('Requires macOS Metal hardware')
    arguments = ['--queue'] if args.queue else []
    return run_native('S6 external Metal', args, arguments, dict(queue=args.queue), check)


if __name__ == '__main__':
    sys.exit(main())
