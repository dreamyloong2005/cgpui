"""Windows progress-v1 process pairs. No window, files or build dependencies."""
from math import isfinite
import re
from statistics import median

from .progress import percentiles, read_trace

WARMUP, SAMPLES = 120, 1200
_LONG_NS = 16_670_000
_FIELDS = ('interval_ns', 'new_calls', 'new_bytes', 'backend_ns', 'queue_submission_ns')
_PHASES = ('all', 'odd', 'even')
_HEADER = re.compile(r'progress-v1 (dx12|vulkan) 0 [0-9]+ [0-9]+ 400 240 [0-9]+(?:\.[0-9]+)?\t[^\t\r\n]+')
_FRAME = re.compile(r'[0-9]{1,20}(?: [0-9]{1,20}){8}')


def launches(pairs):
    if type(pairs) is not int or not 6 <= pairs <= 30 or pairs % 2:
        raise ValueError('Expected an even 6..30 progress pairs')
    return ['baseline', 'candidate', 'candidate', 'baseline'] * (pairs // 2)


def _metrics(rows):
    stats = dict(frames=len(rows), long_interval_ratio=sum(r[0] > _LONG_NS for r in rows) / len(rows))
    for name, values in zip(_FIELDS, zip(*rows), strict=True):
        timed = name.endswith('_ns')
        if not timed:
            stats[name + '_total'] = sum(values)
        for p, value in percentiles(values).items():
            stats[f"{name.removesuffix('_ns')}_{p}" + ('_ns' if timed else '')] = value
    return stats


def _validate(identity):
    if not isinstance(identity, dict):
        raise ValueError('Missing progress identity')
    screen, name = identity.get('screen'), identity.get('adapter_name')
    uploads = identity.get('initial_upload_bytes')
    if (identity.get('backend') not in ('dx12', 'vulkan') or identity.get('software') is not False
            or not isinstance(name, str) or not name.strip() or not name.isprintable()
            or not isinstance(screen, dict) or (screen.get('width'), screen.get('height')) != (400, 240)
            or type(screen.get('scale')) is not float or not isfinite(screen['scale']) or screen['scale'] <= 0
            or type(identity.get('adapter_luid')) is not int or not 0 < identity['adapter_luid'] < 2**64
            or type(identity.get('vendor_id')) is not int or not 0 < identity['vendor_id'] < 2**32
            or (identity.get('warmup'), identity.get('samples')) != (WARMUP, SAMPLES)
            or (identity.get('commands'), identity.get('draws')) != (10, 10)
            or not isinstance(uploads, list) or len(uploads) != 2
            or any(type(n) is not int or not 0 < n < 2**64 for n in uploads)):
        raise ValueError('Expected hardware Windows progress workload with a nonzero LUID')


def parse(data, backend):
    """Fixed 25/75% alternation. The first appearance of each label uploads glyphs."""
    if not isinstance(data, bytes):
        raise ValueError('Expected raw progress log bytes')
    text = data.decode('utf-8').replace('\r\n', '\n')
    lines = text.removesuffix('\n').split('\n')
    if (not _HEADER.fullmatch(lines[0]) or len(lines) != 2 + WARMUP + SAMPLES
            or not all(_FRAME.fullmatch(s) for s in lines[1:])):
        raise ValueError('Incomplete progress diagnostics or unexpected output')
    identity, rows = read_trace(text, backend, WARMUP, SAMPLES)
    identity.update(commands=10, draws=10, initial_upload_bytes=[r[6] for r in rows[:2]])
    _validate(identity)
    work = []
    for i, (interval, calls, size, commands, duration, queue, upload, draws) in enumerate(rows):
        if commands != 10 or draws != 10 or (i >= 2 and upload) or max(rows[i]) >= 2**64:
            raise ValueError(f'Progress work changed at frame {i}')
        work.append((interval, calls, size, duration, queue))
    # Index 121 is the first measured callback (75%); index 120 is its predecessor.
    steady = work[1 + WARMUP:]
    return dict(identity=identity, first_frame=dict(zip(_FIELDS, work[0])),
                metrics=dict(all=_metrics(steady), odd=_metrics(steady[::2]), even=_metrics(steady[1::2])))


def _paired(a, b):
    deltas = [y - x for x, y in zip(a, b, strict=True)]
    center = median(deltas)
    return dict(baseline_median=median(a), candidate_median=median(b), deltas=deltas,
                delta=dict(min=min(deltas), max=max(deltas), median=center,
                           mad=median(abs(x - center) for x in deltas)),
                median_change_pct=median(100 * d / x for x, d in zip(a, deltas)) if all(a) else None,
                candidate_lower=sum(d < 0 for d in deltas), candidate_higher=sum(d > 0 for d in deltas),
                equal=deltas.count(0))


def _compare(groups, keys):
    values = {role: {k: [] for k in keys} for role in ('baseline', 'candidate')}
    for role, metrics in groups:
        if not isinstance(metrics, dict) or metrics.keys() != values[role].keys():
            raise ValueError('Incomplete progress metric set')
        for key, value in metrics.items():
            if key == 'long_interval_ratio':
                valid = type(value) is float and 0 <= value <= 1
            else:
                valid = type(value) is int and 0 <= value < 2**64 * SAMPLES
            if not valid:
                raise ValueError(f'Invalid progress metric: {key}')
            values[role][key].append(value)
    return {k: _paired(values['baseline'][k], values['candidate'][k]) for k in keys}


def summarize(runs):
    """Supply parsed summaries in launch order; the caller binds roles to binary hashes."""
    if not isinstance(runs, list) or len(runs) % 4:
        raise ValueError('Incomplete AB/BA blocks')
    order = launches(len(runs) // 2)
    processes = []
    keys = ('frames', 'long_interval_ratio', 'new_calls_total', 'new_bytes_total') + tuple(
        name.removesuffix('_ns') + f'_p{p}' + ('_ns' if name.endswith('_ns') else '')
        for name in _FIELDS for p in (50, 95, 99))
    for run, role in zip(runs, order, strict=True):
        if not isinstance(run, dict) or set(run) != {'identity', 'first_frame', 'metrics'}:
            raise ValueError('Expected a parsed progress run')
        _validate(run['identity'])
        if run['identity'] != runs[0]['identity']:
            raise ValueError('Progress adapter, viewport or initial uploads changed')
        groups = run['metrics']
        if (not isinstance(groups, dict) or set(groups) != set(_PHASES)
                or any(not isinstance(groups[p], dict) or
                       groups[p].get('frames') != (SAMPLES if p == 'all' else SAMPLES // 2) for p in _PHASES)):
            raise ValueError('Unexpected progress phases')
        processes.append(dict(run, role=role))
    first = _compare(((p['role'], p['first_frame']) for p in processes), _FIELDS)
    metrics = {phase: _compare(((p['role'], p['metrics'][phase]) for p in processes), keys)
               for phase in _PHASES}
    return dict(pairs=len(runs) // 2, identity=runs[0]['identity'], processes=processes,
                long_interval_threshold_ns=_LONG_NS, first_frame=first, metrics=metrics)
