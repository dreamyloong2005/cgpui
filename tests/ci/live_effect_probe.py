"""T2: drive real inspector saves via stdout acknowledgements, never fixed delays."""
import argparse
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import queue
import subprocess
import sys
import tempfile
import threading
import time

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts/dev'))
from watch_effect import EffectWatch
from live_effect_edits import edit, prepare
from live_effect_report import diff_report, save_sample, BACKENDS
from live_effect_rejection import TargetRejection
from live_effect_syntax import SyntaxRejection
from live_effect_process import compilation, remaining, stop_child


def run(exe, backend, folder, report, measure=False, system='win32', *, target=None, reject_target=False):
    deadline = time.monotonic() + (600 if measure else 180)
    rejection = TargetRejection(backend, target, measure) if reject_target else SyntaxRejection()
    watch = EffectWatch(prepare(folder), folder / 'progress.live.json', folder, target=target)
    env = {k: v for k, v in os.environ.items() if not k.startswith('CGPUI_')}
    if system in ('x11', 'wayland'):
        env['CGPUI_LINUX_BACKEND'] = system
    if backend != 'metal':
        env['CGPUI_RENDERER'] = backend
    args = [exe, backend, '--watch-effect', watch.path]
    if measure or reject_target:
        args.append('--measure' if measure else '--reject-target')
    events = queue.Queue()
    remaining(deadline)
    child = subprocess.Popen(args, cwd=folder,
                             stdout=subprocess.PIPE, text=True, encoding='utf-8', errors='replace',
                             env=env)

    def collect():
        for line in child.stdout:
            events.put(line.strip())
        events.put(None)

    steps = []
    diff = None
    timings = []
    start = None
    try:
        threading.Thread(target=collect, daemon=True).start()
        while time.monotonic() < deadline:
            if measure and len(steps) == 6 and start is None and len(timings) < 50:
                start = time.monotonic_ns()
                edit(folder, 2 if len(timings) % 2 == 0 else 4)
            with compilation(min(deadline, time.monotonic() + 30)):
                watch.poll()
            try:
                line = events.get(timeout=remaining(deadline, .02))
            except queue.Empty:
                continue
            remaining(deadline)
            if line is None:
                result = child.wait(timeout=remaining(deadline, 10))
                remaining(deadline)
                if result or len(steps) != 6 or diff is None:
                    raise RuntimeError(f'Native probe exit {result}, {len(steps)} steps')
                if measure and len(timings) != 50:
                    raise ValueError('Incorrect timing count')
                requested_target = watch.target or 'dual'
                diff_report(report, backend, system, steps, diff, watch.revision, measure,
                            requested_target=requested_target)
                remaining(deadline)
                if measure:
                    elapsed = sorted(row['us'] for row in timings)
                    summary = dict(samples=timings, p50_us=elapsed[24], p95_us=elapsed[47],
                                   requested_target=requested_target)
                    (report / 'timings.json').write_text(json.dumps(summary, indent=2) + '\n', encoding='utf-8')
                    print(backend, 'P50 / P95 (us)', elapsed[24], elapsed[47])
                    remaining(deadline)
                rejection.finish(report)
                remaining(deadline)
                return
            if line.startswith('rejection'):
                if not reject_target:
                    raise ValueError('Unexpected prebuild rejection')
                rejection.confirm(line, steps, folder)
            elif line.startswith('diff '):
                if diff is not None or len(steps) != 6 or (measure and len(timings) != 50):
                    raise ValueError('Unexpected replacement-window diff')
                diff = line
            elif line.startswith('present '):
                if not measure or start is None or diff is not None:
                    raise ValueError('Unrequested save acknowledgement')
                elapsed = (time.monotonic_ns() - start) // 1000
                values = map(int, line.split()[1:])
                sample = save_sample(steps, timings, values, watch.revision, elapsed)
                # Audit this publication after stopping its clock, before the next edit.
                sample['package_sha256'] = rejection.verify_save(watch, folder)
                timings.append(sample)
                print(backend, line, elapsed, 'us', flush=True)
                start = None
            elif line.startswith('step '):
                print(backend, line, flush=True)
                step = int(line.split()[1])
                if step != len(steps):
                    raise ValueError('out-of-order step')
                steps.append(line)
                watch = rejection.advance(watch, folder, step)
                edit(folder, step, reject_target)
        raise TimeoutError(backend)
    finally:
        stop_child(child)


def main(argv=None):
    systems = {'win32': ('win32',), 'linux': ('x11', 'wayland'), 'darwin': ('cocoa',)}
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('probe', type=Path)
    parser.add_argument('backend', choices=['dx12', 'vulkan', 'metal'])
    parser.add_argument('--target', choices=['dx12', 'vulkan', 'metal'], help='Single-backend v2 package')
    parser.add_argument('--measure', action='store_true')
    parser.add_argument('--system', choices=systems.get(sys.platform, ()),
                        default='win32' if sys.platform == 'win32' else None, required=sys.platform != 'win32')
    args = parser.parse_args(argv)
    if args.backend not in BACKENDS[args.system] or (args.target and args.target != args.backend):
        parser.error('Expected compatible native system, renderer and effect target')
    target = 'metal' if args.backend == 'metal' else args.target
    stamp = datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S.%fZ')
    output = ROOT / 'build/devtools/runs' / (stamp + '-' + args.backend)
    if args.system != 'win32':
        output = output.with_name(output.name + '-' + args.system)
    output.mkdir(parents=True)
    with tempfile.TemporaryDirectory(prefix='cgpui-live-probe-') as tmp:
        run(args.probe.resolve(), args.backend, Path(tmp), output, args.measure, args.system, target=target)


if __name__ == '__main__':
    main()
