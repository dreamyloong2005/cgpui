"""Supervise a private Progress preview and issue CG1 commands (no network or process attach)."""
import argparse
from datetime import datetime, timezone
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from preview_build import build_preview
from preview_client import Client
from preview_pipes import Child

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tests/ci'))

HOST = {'win32': ('win32',), 'linux': ('x11', 'wayland'), 'darwin': ('cocoa',)}
BACKENDS = {'win32': ('dx12', 'vulkan'), 'x11': ('vulkan',), 'wayland': ('vulkan',), 'cocoa': ('metal',)}


def stage(tmp, jobs):
    try:
        _, path, info = build_preview(ROOT, tmp, jobs)
        exe = tmp / path.name
        payload = path.read_bytes()
        exe.write_bytes(payload)
        exe.chmod(0o700)
        return exe, dict(info, sha256=sha256(payload).hexdigest())
    except (OSError, subprocess.SubprocessError, ValueError, KeyError, TypeError, AttributeError, RuntimeError):
        raise SystemExit('Could not build or verify lab_preview. Check the Release build of examples/inspector.') from None


def batch(exe, cwd, env, args, output):
    def metadata(r, alias=None):
        return dict(id=r.number, window=alias, status=r.status, fields=r.fields, bytes=len(r.pixels))

    with Child([exe], cwd=cwd, env=env, capture=args.allow_capture) as child:
        client = Client(child, args.system, args.backend, args.allow_capture)
        receipts = [metadata(client.handshake)]
        for line in args.command:
            verb, _, rest = line.partition(' ')
            alias, _, arg = rest.partition(' ')
            if verb == 'windows' and not rest:
                reply = client.call('windows', timeout_ms=args.timeout_ms)
            elif verb in ('tree', 'pick', 'act', 'wait', 'capture', 'reload') and alias in ('a', 'b'):
                reply = client.call(verb, alias, arg, args.timeout_ms)
            else:
                raise ValueError('Expected windows or <verb> <a|b> [argument]')
            if reply.pixels:
                from preview_image import export
                export(output / f'{reply.number}-{alias}.png', reply)
            receipts.append(metadata(reply, alias or None))
            print(json.dumps(receipts[-1]))
            if reply.status != 'ok':
                break
        child.finish()
    return dict(protocol='CG1', physical='unverified', receipts=receipts)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--system', choices=HOST.get(sys.platform, ()), required=True)
    parser.add_argument('--backend', choices=('dx12', 'vulkan', 'metal'), required=True)
    parser.add_argument('--jobs', type=int, default=2)
    parser.add_argument('--timeout-ms', type=int, default=3000, help='Per command, excluding startup')
    parser.add_argument('--allow-capture', action='store_true', help='Allow exporting this scene only')
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--probe', action='store_true', help='Check protocol; add --allow-capture for full pixel checks')
    mode.add_argument('--probe-disconnect', action='store_true', help='Check malformed transport before and after startup')
    mode.add_argument('--command', action='append', help='e.g. "act b demo/slider left"; repeat for a single session')
    mode.add_argument('--check-bar', nargs='?', const='40C080', metavar='RRGGBB',
                      help='Check the two-window bar before/after reload; optional expected linear fill')
    mode.add_argument('--retry-bar', metavar='RUN_ID', help='Rerun a failed bar check in a fresh child')
    mode.add_argument('--check-slider', nargs='?', const='66D9C4', metavar='RRGGBB',
                      help='Check focus retirement and the restored slider; optional expected linear fill')
    mode.add_argument('--retry-slider', metavar='RUN_ID', help='Rerun a failed slider check in a fresh child')
    mode.add_argument('--check-rollback', nargs='?', type=int, choices=(5, 50), const=5,
                      help='Check rollback and reset without images; optional expected slider step')
    mode.add_argument('--retry-rollback', metavar='RUN_ID', help='Retry the state-only rollback case')
    args = parser.parse_args(argv)
    if args.probe_disconnect and args.allow_capture:
        parser.error('Disconnect probes never request image access')
    if args.backend not in BACKENDS[args.system] or not 1 <= args.jobs <= 16 or not 1 <= args.timeout_ms <= 10000:
        parser.error('Check backend, jobs (1..16) and timeout (1..10000)')
    runs = ROOT / 'build/devtools/runs'
    slider = args.check_slider is not None or args.retry_slider is not None
    rollback = args.check_rollback is not None or args.retry_rollback is not None
    replay = rollback or slider or args.check_bar is not None or args.retry_bar is not None
    if replay:
        from preview_retry import prepare
        from preview_replay import run
        if rollback and args.allow_capture:
            parser.error('Rollback checks and retries never request image access')
        if not rollback and not args.allow_capture:
            parser.error('Pixel checks and retries require --allow-capture')
        try:
            case, first = prepare(runs, args)
        except ValueError:
            parser.error('Expected a valid assertion or a failed run ID for this case, system and backend')
    runs.mkdir(parents=True, exist_ok=True)
    env = {k: v for k, v in os.environ.items() if not k.startswith('CGPUI_')}
    if sys.platform == 'linux':
        env['CGPUI_LINUX_BACKEND'] = args.system
    if args.backend != 'metal':
        env['CGPUI_RENDERER'] = args.backend
    with TemporaryDirectory(dir=runs, prefix='preview-') as stage_dir:
        tmp = Path(stage_dir)
        exe, info = stage(tmp, args.jobs)
        stamp = datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S.%fZ')
        output = runs / f'{stamp}-session-{args.system}-{args.backend}'
        output.mkdir()
        if replay:
            report = run(exe, tmp, env, output, info, case, first, args.timeout_ms)
        elif args.probe_disconnect:
            from preview_disconnect_probe import probe_disconnect
            report = probe_disconnect(exe, tmp, env, args.system, args.backend)
        elif args.probe:
            from preview_session_probe import probe
            report = probe(exe, tmp, env, args.system, args.backend, args.allow_capture)
        else:
            report = batch(exe, tmp, env, args, output)
        with (output / 'report.json').open('x', encoding='utf-8') as stream:
            json.dump(dict(**report, build=info), stream, indent=2)
    print('Preview report:', output)
    if replay:
        title = 'Rollback' if rollback else 'Slider' if slider else 'Bar'
        print(title + ' check:', report['outcome'], report['failure'] or '', '--', output / 'index.html')
        return 0 if report['outcome'] == 'passed' else 1
    return 0 if args.probe or args.probe_disconnect or report['receipts'][-1]['status'] == 'ok' else 1


if __name__ == '__main__':
    sys.exit(main())
