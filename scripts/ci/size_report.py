"""Build component-lab Release baselines. Only --measure opens native windows."""
import argparse
from datetime import datetime, timezone
import json
import platform
import struct
import subprocess
import sys
import zlib

from size_tools import lab_links, lab_policy, windows
from size_tools.build import ROOT, build, revision
from size_tools.compare import configuration, pe_parts
from size_tools.consumers import CONSUMERS, PROBE, stage
from size_tools.measure import measure


def arguments():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--measure', action='store_true', help='Smoke test and collect progress traces')
    parser.add_argument('--maps', action='store_true',
                        help='Replay five Windows x64 MSVC links with /MAP in a VS developer shell')
    backends = {'win32': ('dx12', 'vulkan'), 'darwin': ('metal',)}.get(sys.platform, ('vulkan',))
    parser.add_argument('--backend', choices=backends, nargs='+',
                        help='Measure one or more backends serially from the same build')
    parser.add_argument('--warmup', type=int, default=120)
    parser.add_argument('--samples', type=int, default=1200)
    parser.add_argument('--runs', type=int, default=1)
    args = parser.parse_args()
    if args.maps and sys.platform != 'win32':
        parser.error('--maps requires Windows x64 MSVC')
    if args.backend and not args.measure:
        parser.error('--backend requires --measure')
    args.backend = args.backend or [backends[0]]
    if len(set(args.backend)) != len(args.backend):
        parser.error('Duplicate backend')
    if not (0 <= args.warmup <= 100000 and 1 <= args.samples <= 100000 and 1 <= args.runs <= 100):
        parser.error('warmup: 0..100000, samples: 1..100000, runs: 1..100')
    return args


def report(directory, args):
    source = revision()
    files, config = build(directory)
    audited = config['triple'] == lab_policy.TRIPLE
    if args.maps and not audited:
        raise ValueError('--maps requires Windows x64 MSVC')
    staged = {}
    consumers = {}
    for name in CONSUMERS:
        executable, info = stage(files[name], directory)
        if sys.platform == 'win32':
            info['pe'] = windows.inspect(executable, config['compiler'])
            pe_parts(info)
        staged[name] = executable
        consumers[name] = info
        info['delta_vs_empty_bytes'] = info['exe_bytes'] - consumers['lab_empty']['exe_bytes']
        print(f"{name:22} {info['exe_bytes']:>10,} B   zip {info['zip_bytes']:>10,} B", flush=True)
    host = dict(os=platform.platform(), machine=platform.machine(), cpu=platform.processor())
    result = dict(schema=1, run_id=directory.name, source=source, host=host, build=config,
                  package=dict(format='zip', method='deflate-9', zlib=zlib.ZLIB_RUNTIME_VERSION,
                               contents='executable only, no symbols or system dependencies'),
                  consumers=consumers)
    if audited:
        links = lab_links.inspect(files, consumers, config['compiler'], directory / 'maps' if args.maps else None)
        result.update(schema=2, policy=lab_policy.policy(), links=links)
        configuration(result)
    if args.measure:
        if sys.platform == 'win32':
            host.update(windows.devices())
        result['measurement'] = measure(directory, staged, files[PROBE], args.backend,
                                        args.warmup, args.samples, args.runs)
    return result


def main():
    args = arguments()
    run_id = datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%S.%fZ')
    directory = ROOT / 'build' / 'size' / run_id
    directory.mkdir(parents=True)
    print(f'Run: {directory}', flush=True)
    try:
        result = report(directory, args)
        temporary = directory / 'report.tmp'
        temporary.write_text(json.dumps(result, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
        temporary.rename(directory / 'report.json')
    except (OSError, subprocess.SubprocessError, ValueError, KeyError, struct.error) as exc:
        (directory / 'failed.txt').write_text(str(exc), encoding='utf-8')
        print(f'Baseline failed: {exc}', file=sys.stderr)
        return 1
    print(directory / 'report.json')
    return 0


if __name__ == '__main__':
    sys.exit(main())
