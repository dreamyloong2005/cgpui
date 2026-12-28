"""P0: correlate Progress request wall times, UI polling and per-window renderer CPU stages."""
import argparse
import json
import subprocess
import sys

from preview_session import BACKENDS, HOST
from preview_reload_probe import probe
from preview_layout_probe import LAYOUTS


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--system', required=True, choices=HOST.get(sys.platform, ()))
    parser.add_argument('--backend', required=True, choices=('dx12', 'vulkan'))
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--count', type=int, default=48)
    parser.add_argument('--gap-us', type=int, default=300)
    parser.add_argument('--allow-software', action='store_true')
    parser.add_argument('--native-submit', action='store_true',
                        help='Also time the CPU call into ExecuteCommandLists or vkQueueSubmit')
    parser.add_argument('--thread-cpu', action='store_true',
                        help='Bracket each --native-submit with calling-thread CPU time readings')
    parser.add_argument('--layout', choices=LAYOUTS,
                        help='Win32: temporarily pin test windows. covered: B over A; occluded: opaque popup over both')
    parser.add_argument('--upper-edge', action='store_true',
                        help='Position the whole --layout trial at the upper rather than lower work-area edge')
    parser.add_argument('--fail-on-tail', action='store_true', help='Fail on any request taking at least 400 ms')
    args = parser.parse_args(argv)
    if args.layout and args.system != 'win32':
        parser.error('--layout needs a local unlocked Win32 desktop')
    if args.upper_edge and not args.layout:
        parser.error('--upper-edge requires --layout')
    if args.thread_cpu and not args.native_submit:
        parser.error('--thread-cpu requires --native-submit')
    if (args.backend not in BACKENDS[args.system] or not 1 <= args.jobs <= 16 or
            not 2 <= args.count <= 200 or not 0 <= args.gap_us <= 100_000):
        parser.error('Require supported backend, 1–16 jobs, 2–200 reloads and 0–100000 us gap')
    try:
        report = probe(args.system, args.backend, args.jobs, args.count, args.gap_us, args.allow_software,
                       native_submit=args.native_submit, thread_cpu=args.thread_cpu, layout=args.layout,
                       upper=args.upper_edge)
    except (ValueError, OSError, RuntimeError, subprocess.SubprocessError) as error:
        parser.exit(1, f'Reload experiment failed: {error}\n')
    print(json.dumps(report, separators=(',', ':')))
    return int(args.fail_on_tail and any(v['slow_ids'] for v in report['summary'].values()))


if __name__ == '__main__':
    sys.exit(main())
