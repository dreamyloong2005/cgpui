"""Audit current scene3d pressure/cycles stdout. Check each process exit code separately."""
import argparse
import json
import math
from pathlib import Path
import re
import sys


PROCESS = {
    'windows': ('working_set_bytes', 'private_commit_bytes', 'handles'),
    'linux': ('rss_bytes', 'rss_anon_bytes', 'fds'),
    'macos': ('resident_bytes', 'physical_footprint_bytes'),
}
BACKENDS = {'vulkan': 1, 'metal': 2, 'dx12': 3}
IMAGES = ('color', 'depth', 'atlas')


def fields(line, prefix):
    if not line.startswith(prefix + ' '):
        raise ValueError(f'expected {prefix}')
    result = {}
    for word in line[len(prefix):].split():
        key, _, value = word.partition('=')
        if not key or not value or key in result:
            raise ValueError(f'invalid or duplicate field {key} in {prefix}')
        result[key] = value
    return result


def number(row, key):
    value = row.pop(key, '')
    if not re.fullmatch(r'[0-9]{1,20}', value) or int(value) >= 2**64:
        raise ValueError(f'invalid or missing {key}')
    return int(value)


def workload(header, summary):
    scenario = summary.split()[0].removeprefix('scene3d.')
    row = fields(summary, 'scene3d.' + scenario)
    backend = row.pop('backend', '')
    if backend not in BACKENDS or scenario not in ('pressure', 'cycles'):
        raise ValueError('missing or invalid scene3d result')
    suffix = ''
    result = dict(scenario=scenario, backend=backend)
    if scenario == 'pressure':
        batches = number(row, 'batches')
        seconds = row.pop('elapsed_s', '')
        if not 1 <= batches <= 1024 or not re.fullmatch(r'[0-9]+(?:\.[0-9]+)?(?:e[+-]?[0-9]+)?', seconds):
            raise ValueError('invalid pressure workload')
        if not math.isfinite(float(seconds)) or float(seconds) <= 0:
            raise ValueError('invalid elapsed time')
        suffix = rf' generation=([0-9]+) backend={BACKENDS[backend]}'
        fixed = dict(warmup_batches='1', scene_frames=str((1 + batches) * 80), empty_frames=str(1 + batches * 4))
        result.update(batches=batches, elapsed_s=float(seconds))
    else:
        fixed = dict(cycles='100', frames='200', idle_ms='3000')
    if row != dict(fixed, captured='0', retirement='ok'):
        raise ValueError('wrong frame counts or incomplete retirement')
    match = re.fullmatch(r'adapter=([^=]+) software=([01])' + suffix, header)
    if not match:
        raise ValueError('missing or mismatched adapter header')
    result.update({key: int(value) for key, value in fixed.items()})
    if scenario == 'pressure':
        result['generation'] = number({'generation': match[3]}, 'generation')
    return dict(result, adapter=match[1], software=match[2] == '1')


def checkpoints(run):
    if run['scenario'] == 'cycles':
        for cycle in range(1, 101):
            yield 'open', cycle, (cycle,) * 3
            yield 'closed', cycle, (cycle,) * 3
        yield 'idle', 100, (100,) * 3
    else:
        yield 'initial', 0, (0, 0, 0)
        atlases = {'dx12': 17, 'vulkan': 48, 'metal': 64}[run['backend']]
        for cycle in range(run['batches'] + 1):
            totals = tuple((cycle + 1) * n for n in (48, 48, atlases))
            yield 'live', cycle, totals
            drained = 'destroyed' if cycle == run['batches'] else ('empty' if cycle else 'warm')
            yield drained, cycle, totals


def dxgi(row, run):
    missing = row.pop('sample', None)
    reason = row.pop('reason', None) if missing == 'unavailable' else None
    if missing is not None and reason not in ('missing_luid', 'adapter_lookup'):
        raise ValueError('invalid DXGI failure')
    luid = None if reason == 'missing_luid' else number(row, 'luid')
    if number(row, 'node') or run.setdefault('luid', luid) != luid:
        raise ValueError('DXGI node or adapter changed')
    if reason == 'adapter_lookup' and not re.fullmatch(r'-[0-9]+', row.pop('hresult', '')):
        raise ValueError('missing adapter lookup error')
    values = {}
    for segment in ('local', 'non_local'):
        unavailable = reason is not None
        if row.get(segment) == 'unavailable':
            if unavailable or not re.fullmatch(r'-[0-9]+', row.pop(segment + '_hresult', '')):
                raise ValueError(f'invalid {segment} error')
            del row[segment]
            unavailable = True
        for key in (segment + '_usage_bytes', segment + '_budget_bytes'):
            values[key] = None if unavailable else number(row, key)
    if row:
        raise ValueError('unexpected DXGI fields')
    return values


def ranges(samples):
    result = dict(samples=len(samples))
    for key in samples[0]:
        values = [s[key] for s in samples if s[key] is not None]
        result[key] = dict(available=len(values), first=samples[0][key], last=samples[-1][key],
                           min=min(values, default=None), max=max(values, default=None))
    return result


def summarize(text):
    lines = [line.strip() for line in text.splitlines() if line.strip()]
    if len(lines) < 2:
        raise ValueError('incomplete scene3d log')
    run = workload(lines[0], lines[-1])
    records = iter(lines[1:-1])
    groups = {}
    previous = dict.fromkeys(IMAGES, 0)
    for stage, cycle, totals in checkpoints(run):
        suffix = f' stage={stage} cycle={cycle}'
        row = fields(next(records, ''), 'scene3d.images' + suffix)
        for name, expected in zip(IMAGES, totals):
            created, retired = number(row, name + '_created'), number(row, name + '_retired')
            live = stage in ('live', 'open')
            if created != expected or not previous[name] <= retired <= created or live != (retired < created):
                raise ValueError(f'inconsistent {name} counters at{suffix}')
            previous[name] = retired
        if row != {'ok': '1'}:
            raise ValueError('failed image audit at' + suffix)
        row = fields(next(records, ''), 'scene3d.process' + suffix)
        platform = row.pop('platform', '')
        if platform not in PROCESS or run.setdefault('platform', platform) != platform:
            raise ValueError('missing, unsupported or inconsistent platform')
        values = {key: number(row, key) for key in PROCESS[platform]}
        if row or (run['backend'] == 'dx12' and platform != 'windows') or (
                run['backend'] == 'metal' and platform != 'macos'):
            raise ValueError('unexpected process sample or backend')
        if platform == 'windows':
            values.update(dxgi(fields(next(records, ''), 'scene3d.dxgi' + suffix), run))
        groups.setdefault('warmup_live' if stage == 'live' and cycle == 0 else stage, []).append(values)
    if next(records, None) is not None:
        raise ValueError('unexpected records after final checkpoint')
    return dict(run, retired=previous, stages={key: ranges(rows) for key, rows in groups.items()})


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', type=Path, nargs='+', help='one UTF-8 stdout log per process')
    reports = []
    for path in parser.parse_args(argv).logs:
        try:
            reports.append(dict(log=str(path), **summarize(path.read_text(encoding='utf-8-sig'))))
        except (ValueError, OSError) as exc:
            parser.error(f'{path}: {exc}')
    print(json.dumps(reports, indent=2, allow_nan=False))


if __name__ == '__main__':
    sys.exit(main())
