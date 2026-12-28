"""Summarize balanced lab_studio_stream logs. Check each process exit code before calling."""
import argparse
import json
import math
from pathlib import Path
import re
from statistics import median
import sys


MODES = ('control', 'history', 'full')
BACKENDS = {'win32': ('dx12', 'vulkan'), 'x11': ('vulkan',),
            'wayland': ('vulkan',), 'cocoa': ('metal',)}
WARMUP, ROUNDS = 5, 30
STEPS = 2 * (WARMUP + ROUNDS)  # edit and undo each append a batch
SERIES = ('edit', 'edit_build', 'undo', 'undo_build')
TIMINGS = tuple(f'{name}_p{p}_ms' for name in SERIES for p in (50, 95))
HEADER = re.compile(r'([^=]+?) software=([01]) scale=(\S+) plot=([1-9][0-9]{0,3})x([1-9][0-9]{0,3})')
NUMBER = re.compile(r'[0-9]+(?:\.[0-9]+)?(?:[eE][+-]?[0-9]+)?')


def number(value, key):
    if not NUMBER.fullmatch(value):
        raise ValueError(f'invalid {key}')
    result = float(value)
    if not math.isfinite(result) or result <= 0:
        raise ValueError(f'invalid {key}')
    return result


def device(header):
    match = HEADER.fullmatch(header)
    if not match:
        raise ValueError('expected adapter, software flag, scale and plot')
    name, software, scale, width, height = match.groups()
    scale = number(scale, 'scale')
    width, height = int(width), int(height)
    # Chart::layout requires at least 340x200 logical, including 96x80
    # of decorations. The native window may be clamped by its desktop.
    if (width < 244 * scale or height < 120 * scale or max(width, height) > 8192
            or width * height > 8 * 1024 * 1024):
        raise ValueError('invalid physical plot dimensions')
    return dict(adapter=name.strip(), software=software == '1', scale=scale,
                plot=dict(width=width, height=height))


def counts(mode, plot, payloads=()):
    points = 1_000_000 + (0 if mode == 'control' else STEPS * 4096)
    uploads = STEPS if mode in ('full', 'compact') else 0
    area = plot['width'] * plot['height']
    if mode == 'compact':
        if len(payloads) != STEPS or any(n % 512 or not 0 < n <= 3 * area for n in payloads):
            raise ValueError('expected 70 aligned nonempty atlas payloads within the plot budget')
        requested = sum(payloads)
    else:
        requested = uploads * area * 4
    return dict(points=points, visible=250_000 if mode == 'history' else points,
                uploads_including_warmup=uploads, requested_bytes=requested)


def parse(text, backend, system, compact=False):
    return _parse(text, backend, system, compact)[:4]


def _parse(text, backend, system, compact):
    if re.search(r'failed|timeout|timed\s+out', text, re.IGNORECASE):
        raise ValueError('failure or timeout in process output')
    # Tolerate unrelated build and slow-frame diagnostics, but not a second
    # or malformed device/result line among them.
    lines = [line.strip() for line in text.splitlines()
             if re.search(r'studio\.stream|(?:^|\s)(?:software|plot)=', line)]
    if len(lines) != 2 or not lines[1].startswith('studio.stream '):
        raise ValueError('expected one device and one studio.stream result')
    identity = device(lines[0])
    fields = {}
    for item in lines[1].split()[1:]:
        key, sep, value = item.partition('=')
        if not sep or not value or key in fields:
            raise ValueError(f'malformed or duplicate field: {key}')
        fields[key] = value
    mode = fields.pop('mode', None)
    payloads = ()
    if compact and mode == 'compact':
        values = fields.pop('payloads', '').split(',')
        if any(not re.fullmatch(r'[1-9][0-9]{0,7}', value) for value in values):
            raise ValueError('missing or invalid compact payloads')
        payloads = tuple(map(int, values))
    elif mode not in MODES:
        raise ValueError('missing or invalid mode')
    fixed = dict(input='injected', physical='unverified', endpoint='after_frame', source='restored',
                 backend=backend, system=system, warmup=WARMUP, rounds=ROUNDS,
                 **counts(mode, identity['plot'], payloads))
    for key, value in fixed.items():
        if fields.pop(key, None) != str(value):
            raise ValueError(f'expected {key}={value}')
    parsed = fields.pop('max_parsed', None)
    if parsed not in ('1', '2', '3') or fields.pop('max_projected', None) != '1':
        raise ValueError('invalid Markdown parse or projection count')
    if set(fields) != set(TIMINGS):
        raise ValueError('missing or unexpected timing fields')
    times = {key: number(fields[key], key) for key in TIMINGS}
    for name in SERIES:
        if not times[f'{name}_p50_ms'] <= times[f'{name}_p95_ms'] < 60_000:
            raise ValueError(f'out-of-order or out-of-range {name} percentiles')
    for action in ('edit', 'undo'):
        for p in (50, 95):
            if times[f'{action}_build_p{p}_ms'] > times[f'{action}_p{p}_ms']:
                raise ValueError(f'{action} build exceeds end-to-end p{p}')
    return identity, mode, int(parsed), times, payloads


def summarize(paths, backend, system, compact=False):
    if backend not in BACKENDS.get(system, ()):
        raise ValueError('unsupported backend/system pair')
    groups = {name: [] for name in MODES}
    if compact:
        groups['compact'] = []
    atlas = ()
    identity = None
    seen_files, seen_results = set(), set()
    for path in paths:
        try:
            if not path.is_file():
                raise ValueError('expected a regular log file')
            stat = path.stat()
            key = (stat.st_dev, stat.st_ino) if stat.st_ino else path.resolve()
            if key in seen_files:
                raise ValueError('repeated log file')
            seen_files.add(key)
            text = path.read_text(encoding='utf-8-sig')
            current, mode, parsed, times, payloads = _parse(text, backend, system, compact)
            if mode == 'compact':
                if atlas and payloads != atlas:
                    raise ValueError('per-frame compact uploads changed between processes')
                atlas = payloads
            if identity is not None and current != identity:
                raise ValueError('inconsistent adapter, software flag, scale or plot')
            identity = current
            sample = mode, tuple(times.values())
            if sample in seen_results:
                raise ValueError('repeated process result')
            seen_results.add(sample)
            groups[mode].append((parsed, times))
        except (OSError, ValueError) as exc:
            raise ValueError(f'{path}: {exc}') from exc
    size = len(groups['control'])
    if not size or any(len(group) != size for group in groups.values()):
        raise ValueError('expected equal nonzero log counts for ' + ', '.join(groups))
    modes = {}
    for name, runs in groups.items():
        modes[name] = dict(**counts(name, identity['plot'], atlas), max_projected=1,
                           max_parsed=max(parsed for parsed, _ in runs),
                           median={key: median(times[key] for _, times in runs) for key in TIMINGS})
    return dict(**identity, backend=backend, system=system, input='injected', physical='unverified',
                endpoint='after_frame', source='restored', warmup=WARMUP, rounds=ROUNDS,
                aggregation='median_of_process_percentiles', processes_per_mode=size, modes=modes)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--backend', required=True, choices=('dx12', 'vulkan', 'metal'))
    parser.add_argument('--system', required=True, choices=tuple(BACKENDS))
    parser.add_argument('--compact', action='store_true', help='require a fourth group of compact logs')
    parser.add_argument('logs', type=Path, nargs='+', help='one UTF-8 log per independent process')
    args = parser.parse_args(argv)
    try:
        result = summarize(args.logs, args.backend, args.system, args.compact)
    except ValueError as exc:
        print(f'studio.stream: {exc}', file=sys.stderr)
        return 2
    print(json.dumps(result, indent=2, allow_nan=False))
    return 0


if __name__ == '__main__':
    sys.exit(main())
