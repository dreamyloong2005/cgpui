"""R0 static-tree callback and CPU diagnostics, not GPU times or causal estimates."""
import re
from statistics import median


ORDER = ('stable', 'alternate', 'alternate', 'stable')
_HEADER = frozenset('software vendor luid width height scale_milli nodes warmup frames observed'.split())
_COUNTERS = ('calls', 'bytes', 'commands', 'uploads', 'draws', 'attempts')
_CLOCKS = ('backend', 'submit')
_OBSERVED = _CLOCKS + ('render', 'layout', 'paint', 'forward')
_FRAME = frozenset(('i', 'dark', 'elapsed_ns', *_COUNTERS))
_LONG_NS = 16_670_000


def _read(line, tag):
    label, *tokens = line.split(' ')
    if label != tag:
        raise ValueError(f'Expected {tag}')
    row = {}
    for token in tokens:
        key, _, value = token.partition('=')
        if not value or key in row:
            raise ValueError(f'Missing or duplicate {key} in {tag}')
        if tag == 'theme.begin' and key in ('mode', 'backend', 'adapter'):
            row[key] = value
        elif re.fullmatch(r'0|[1-9][0-9]{0,19}', value):
            row[key] = int(value)
        else:
            raise ValueError(f'Invalid {key} in {tag}')
    return row


def _fields(row, numbers, extra=()):
    if not isinstance(row, dict) or row.keys() != numbers.union(extra):
        raise ValueError('Missing or unexpected theme fields')
    for key in numbers:
        limit = 2**32 if key in ('vendor', 'scale_milli', 'attempts') else 2**64
        if type(row[key]) is not int or not 0 <= row[key] < limit:
            raise ValueError(f'Invalid unsigned {key}')


def _validate(run, mode):
    _fields(run, _HEADER, ('mode', 'backend', 'adapter', 'samples'))
    if not isinstance(run['adapter'], str) or not re.fullmatch(r'(?:[0-9a-f]{2}){1,1024}', run['adapter']):
        raise ValueError('Expected hex-encoded adapter name')
    if (mode not in ORDER or run['mode'] != mode or run['backend'] not in ('dx12', 'vulkan', 'metal')
            or run['software'] > 1 or run['observed'] > 1 or not 100 <= run['scale_milli'] <= 32000
            or (run['width'], run['height']) != (400, 240)
            or (run['nodes'], run['warmup'], run['frames']) != (1001, 120, 1200)):
        raise ValueError('Invalid theme mode, device or workload')
    rows = run['samples']
    if not isinstance(rows, list) or len(rows) != 1321:
        raise ValueError('Expected first frame, 120 warmup and 1200 measured frames')
    clocks = _OBSERVED if run['observed'] else _CLOCKS
    fields = _FRAME.union(name + '_ns' for name in clocks)
    previous = 0
    for i, row in enumerate(rows):
        _fields(row, fields)
        if (row['i'] != i or row['dark'] != (i % 2 if mode == 'alternate' else 0)
                or row['elapsed_ns'] <= previous or not row['commands'] or not row['draws']
                or not row['attempts'] or row['submit_ns'] > row['backend_ns']):
            raise ValueError(f'Unexpected theme frame {i}')
        previous = row['elapsed_ns']


def parse(text, mode, *, reserve_bytes=0):
    """Caller also checks native exit status and the requested backend."""
    if not isinstance(text, str):
        raise ValueError('Expected native theme log')
    if 'CGPUI: Vulkan shutdown wait failed' in text:
        raise ValueError('Vulkan retirement failed')
    lines = (s for s in text.replace('\r\n', '\n').split('\n') if s.lstrip().startswith('theme.'))
    if reserve_bytes and next(lines, '') != f'theme.reserve bytes={reserve_bytes}':
        raise ValueError('Missing static theme reservation marker')
    run = _read(next(lines, ''), 'theme.begin')
    _fields(run, _HEADER, ('mode', 'backend', 'adapter'))
    run['samples'] = [_read(next(lines, ''), 'theme.frame') for _ in range(1321)]
    if next(lines, '') != 'theme.end frames=1321' or next(lines, None) is not None:
        raise ValueError('Missing theme completion or extra records')
    _validate(run, mode)
    return run


def _metrics(rows):
    count = len(rows)
    stats = dict(frames=count, dark_frames=sum(r['dark'] for r in rows),
                 retried_frames=sum(r['attempts'] > 1 for r in rows),
                 long_interval_ratio=sum(r['interval_ns'] > _LONG_NS for r in rows) / count)
    clocks = _OBSERVED if 'render_ns' in rows[0] else _CLOCKS
    for name in ('interval', *clocks, *_COUNTERS):
        suffix = '' if name in _COUNTERS else '_ns'
        ordered = sorted(r[name + suffix] for r in rows)
        if not suffix:
            stats[name + '_total'] = sum(ordered)
        for p in (50, 95, 99):
            stats[f'{name}_p{p}{suffix}'] = ordered[(count * p - 1) // 100]
    return stats


def steady_rows(run):
    rows = run['samples']
    # Difference before splitting by parity or attempts. The first measured frame
    # starts at the last warmup callback, not at launch or two frames ago.
    return [dict(r, interval_ns=r['elapsed_ns'] - rows[r['i'] - 1]['elapsed_ns'])
            for r in rows[1 + run['warmup']:]]


def _process(run):
    first = run['samples'][0]
    steady = steady_rows(run)
    return dict(mode=run['mode'], first_frame_ns=first['elapsed_ns'], first_frame_calls=first['calls'],
                first_frame_bytes=first['bytes'], first_frame_attempts=first['attempts'],
                metrics=dict(all=_metrics(steady), odd=_metrics(steady[::2]), even=_metrics(steady[1::2])))


def _spread(values):
    center = median(values)
    return dict(min=min(values), max=max(values), median=center, mad=median(abs(x - center) for x in values))


def paired(stable, alternate, *, label='alternate'):
    deltas = [b - a for a, b in zip(stable, alternate, strict=True)]
    changes = [100 * d / a for d, a in zip(deltas, stable, strict=True) if a]
    return dict(deltas=deltas, delta=_spread(deltas),
                median_change_pct=median(changes) if len(changes) == len(stable) else None,
                **{f'{label}_lower': sum(d < 0 for d in deltas), f'{label}_higher': sum(d > 0 for d in deltas)},
                equal=deltas.count(0))


def summarize(runs):
    """Pair adjacent processes in launch order, retaining alternate minus stable signs."""
    if not isinstance(runs, list) or not 12 <= len(runs) <= 60 or len(runs) % 4:
        raise ValueError('Expected 6..30 pairs in complete AB/BA blocks')
    identity = None
    for i, run in enumerate(runs):
        _validate(run, ORDER[i % 4])
        header = {key: run[key] for key in sorted(_HEADER | {'backend', 'adapter'})}
        header['adapter_name'] = bytes.fromhex(run['adapter']).decode('utf-8', errors='replace')
        if identity is not None and identity != header:
            raise ValueError('Theme adapter, backend, scale or workload changed across processes')
        identity = header
    processes = [_process(run) for run in runs]
    modes = {name: {} for name in ORDER[:2]}
    comparisons = {}
    for phase, metrics in processes[0]['metrics'].items():
        comparisons[phase] = {}
        for name in modes:
            modes[name][phase] = {}
        for key in metrics:
            groups = {name: [p['metrics'][phase][key] for p in processes if p['mode'] == name] for name in modes}
            for name, values in groups.items():
                modes[name][phase][key] = _spread(values)
            comparisons[phase][key] = paired(groups['stable'], groups['alternate'])
    return dict(identity=identity, long_interval_threshold_ns=_LONG_NS, processes=processes, modes=modes,
                paired=dict(pairs=len(runs) // 2, metrics=comparisons))
