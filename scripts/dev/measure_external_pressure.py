"""Run the S6 pressure probe serially. Raw logs survive a rejected run."""
import argparse
import json
import os
from pathlib import Path
import platform
import subprocess
import sys

if __package__:
    from .chart_pairs import identity
    from .external_pressure_samples import parse
    from .external_pressure_summary import MODE_ABBA, summarize
else:
    from chart_pairs import identity
    from external_pressure_samples import parse
    from external_pressure_summary import MODE_ABBA, summarize


def desktop():
    if sys.platform != 'win32':
        return None
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'ci'))
    try:
        from windows_session import session
        return session()
    finally:
        sys.path.pop(0)


def record(args):
    executable = args.probe.resolve(strict=True)
    args.output.mkdir(parents=True, exist_ok=False)
    env = dict(os.environ, CGPUI_RENDERER=args.backend)
    if args.surface != 'win32':
        env['CGPUI_LINUX_BACKEND'] = args.surface
    order = (MODE_ABBA[args.mode] * (args.runs // 2)
             if args.mode in MODE_ABBA else [args.mode] * args.runs)
    settings = ('CGPUI_VULKAN_DEVICE', 'CGPUI_DX12_ADAPTER', 'CGPUI_DX12_DEBUG',
                'CGPUI_DX12_GPU_VALIDATION', 'VK_INSTANCE_LAYERS', 'VK_LAYER_VALIDATE_SYNC',
                'VK_LOADER_DRIVERS_DISABLE', 'WAYLAND_DISPLAY', 'DISPLAY')
    header = dict(binary=identity(executable), os=platform.platform(), backend=args.backend,
                  surface=args.surface, order=order, allow_software=args.allow_software,
                  settings={k: env.get(k) for k in settings}, session=desktop())
    (args.output / 'inputs.json').write_text(json.dumps(header, indent=2), encoding='utf-8')
    runs = []
    for index, mode in enumerate(order, 1):
        if desktop() != header['session'] or identity(executable) != header['binary']:
            raise ValueError('Session or executable changed before the next process')
        stem = f'{index:02}-{mode}'
        print(stem, flush=True)
        command = [str(executable), args.backend, mode]
        if args.allow_software:
            command.append('--allow-software')
        raw = args.output / (stem + '.log')
        status = args.output / (stem + '.json')
        try:
            with raw.open('xb') as log:
                result = subprocess.run(command, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=180)
        except subprocess.TimeoutExpired as error:
            status.write_text(json.dumps(dict(exit=None, timeout_seconds=error.timeout,
                                              session=desktop(), raw=identity(raw))), encoding='utf-8')
            raise
        after = desktop()
        status.write_text(json.dumps(
            dict(exit=result.returncode, session=after, raw=identity(raw))), encoding='utf-8')
        if result.returncode:
            raise ValueError(f'{stem} exited with {result.returncode}; see {raw}')
        if after != header['session'] or identity(executable) != header['binary']:
            raise ValueError('Session or executable changed during measurement')
        runs.append(parse(raw.read_text(encoding='utf-8'), args.backend, args.surface, mode, args.allow_software))
    return header, runs


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('probe', type=Path)
    cli.add_argument('backend', choices=['dx12', 'vulkan'])
    cli.add_argument('surface', choices=['win32', 'x11', 'wayland'])
    cli.add_argument('mode', choices=['inline', 'queue', 'reuse', *MODE_ABBA],
                     help='pairs compares inline/queue; queues compares queue/reuse (DX12 hardware only)')
    cli.add_argument('output', type=Path)
    cli.add_argument('--runs', type=int, default=1, help='processes per mode; even for AB/BA pairs')
    cli.add_argument('--allow-software', action='store_true')
    args = cli.parse_args(argv)
    if not 1 <= args.runs <= 100 or args.mode in MODE_ABBA and args.runs % 2:
        cli.error('Need 1..100 runs per mode, even for pairs or queues')
    if args.mode in ('reuse', 'queues') and (args.backend, args.surface) != ('dx12', 'win32'):
        cli.error('Queue reuse requires hardware DX12 on Windows')
    if args.allow_software and (args.mode != 'inline' or args.backend != 'vulkan'):
        cli.error('Only inline Vulkan may opt into software')
    host = 'win32' if args.surface == 'win32' else 'linux'
    if sys.platform != host or host == 'linux' and args.backend != 'vulkan':
        cli.error('Unsupported platform or backend')
    try:
        header, runs = record(args)
        report = dict(inputs=header, summary=summarize(runs))
        with (args.output / 'report.json').open('x', encoding='utf-8') as output:
            json.dump(report, output, indent=2, allow_nan=False)
        print(f"Verified {len(runs)} processes: {runs[0]['adapter']}")
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        print(f'S6 pressure: {error}', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
