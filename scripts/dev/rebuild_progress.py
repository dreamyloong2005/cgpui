"""Rebuild and restart only the opt-in Progress example; not in-place C++ patching."""
import argparse
import json
import sys

from preview_rebuild import Supervisor, snapshot
from preview_session import BACKENDS, HOST


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--system', required=True, choices=HOST.get(sys.platform, ()))
    parser.add_argument('--backend', required=True, choices=('dx12', 'vulkan', 'metal'))
    parser.add_argument('--jobs', type=int, default=2)
    parser.add_argument('--schema', type=int, choices=(1, 2), default=2)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--probe', action='store_true', help='Exercise both versions and rollback checks')
    mode.add_argument('--probe-source', action='store_true', help='Rebuild an isolated Progress entry and headers')
    args = parser.parse_args(argv)
    if not 1 <= args.jobs <= 16 or args.backend not in BACKENDS[args.system]:
        parser.error('Check jobs (1..16) and renderer')
    if args.probe_source:
        if sys.platform not in ('win32', 'linux'):
            parser.error('The source probe requires MSVC or Linux GCC')
        from preview_source_probe import probe
        print(json.dumps(probe(args.system, args.backend, args.jobs)))
        return 0
    with Supervisor(args.system, args.backend, args.jobs) as run:
        if args.probe:
            from preview_rebuild_probe import exercise
            result = exercise(run)
        else:
            print('Edit trusted Progress sources, then press Enter to rebuild. q exits.', flush=True)
            for line in sys.stdin:
                if line.strip() == 'q':
                    break
                if line.strip():
                    continue
                old = run.pid
                try:
                    run.rebuild(args.schema)
                except (RuntimeError, ValueError, OSError):
                    if not old or run.pid != old:
                        raise
                    print('Rejected candidate. Old preview retained.', flush=True)
                    continue
                print(json.dumps(dict(restarted=run.build, state=snapshot(run.client))), flush=True)
    if args.probe:
        print(json.dumps(dict(result, clean_exit=True)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
