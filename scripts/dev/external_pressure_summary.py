"""Summarize parsed S6 pressure runs without pooling independent processes."""
from statistics import median

if __package__:
    from .chart_pairs import metric
    from .scene_watermarks import ranges
else:
    from chart_pairs import metric
    from scene_watermarks import ranges


MODE_ABBA = {'pairs': ['inline', 'queue', 'queue', 'inline'], 'queues': ['queue', 'reuse', 'reuse', 'queue']}
_CHECKPOINTS = [('drained', i) for i in range(0, 301, 25)] + [('closed', 300)]


def _identity(run):
    rows = run['memory']
    if [(row['stage'], row['cycle']) for row in rows] != _CHECKPOINTS:
        raise ValueError('Missing or unordered S6 memory checkpoints')
    platform = rows[0]['platform']
    luid = rows[0].get('luid')
    if any(row['platform'] != platform or row.get('luid') != luid for row in rows):
        raise ValueError('Platform or LUID changed within a process')
    mode = run['mode']
    backend = run.get('backend')  # Previously parsed inline/queue runs may not carry this field.
    if mode not in ('inline', 'queue', 'reuse') or (mode != 'inline' and run['software']):
        raise ValueError('Invalid S6 producer mode or adapter')
    if mode == 'reuse' and (platform != 'windows' or backend != 'dx12'):
        raise ValueError('Queue reuse requires Windows DX12')
    keys = ('adapter', 'software', 'width', 'height')
    return dict({name: run[name] for name in keys}, platform=platform, luid=luid, backend=backend)


def _watermarks(rows):
    # Keep unavailable segments as null; never mix the post-teardown
    # observation into the min/max or delta of the drained series.
    labels = ('platform', 'stage', 'cycle', 'luid')
    return ranges([{k: v for k, v in row.items() if k not in labels} for row in rows])


def _distribution(name, values):
    ordered = sorted(values)
    stats = {f'{name}_p{p}_ns': ordered[(len(ordered) * p - 1) // 100] for p in (50, 95, 99)}
    stats[f'{name}_max_ns'] = ordered[-1]
    return stats


def _process(run):
    rows = run['samples']
    if len(rows) != 300 or any(
            row['cycle'] != i or row['blocked'] != int(run['mode'] != 'inline')
            or any(len(row[key]) != 4 for key in ('ui_ns', 'submit_ns', 'present_ns'))
            for i, row in enumerate(rows, 1)):
        raise ValueError('Incomplete, reordered or mislabelled S6 pressure cycles')

    metrics = {}
    for name in ('host', 'producer', 'ready'):
        metrics.update(_distribution(name, (row[name + '_ns'] for row in rows)))
    for name in ('ui', 'submit', 'present'):
        values = [value for row in rows for value in row[name + '_ns']]
        metrics.update(_distribution(name, values))
        if name == 'ui':
            metrics['long_frames'] = sum(value > 16_667_000 for value in values)
            for i in range(4):
                metrics.update(_distribution(f'ui_{i + 1}', values[i::4]))
    memory = dict(drained=_watermarks(run['memory'][:-1]), closed=_watermarks(run['memory'][-1:]))
    return dict(mode=run['mode'], metrics=metrics, memory=memory)


def _mode(rows):
    summary = {}
    for key in rows[0]:
        values = [row[key] for row in rows]
        summary[key] = dict(median=median(values), min=min(values), max=max(values))
    return dict(runs=len(rows), metrics=summary)


def summarize(runs):
    """Input is one or more parse() results in actual launch order."""
    if not isinstance(runs, list) or not runs:
        raise ValueError('Expected at least one pressure run')
    identity = _identity(runs[0])
    if any(_identity(run) != identity for run in runs[1:]):
        raise ValueError('Device, framebuffer or platform changed between pressure runs')
    order = [run['mode'] for run in runs]
    paired = len(set(order)) > 1
    if paired and not any(order == block * (len(order) // 4) for block in MODE_ABBA.values()):
        raise ValueError('Require complete inline/queue or queue/reuse AB,BA pairs, never mixed')
    if paired and identity['platform'] == 'windows' and identity['luid'] is None:
        raise ValueError('Paired Windows pressure requires adapter LUID')

    processes = [_process(run) for run in runs]
    groups = {}
    for process in processes:
        groups.setdefault(process['mode'], []).append(process['metrics'])
    modes = {name: _mode(rows) for name, rows in groups.items()}
    comparison = None
    if paired:
        # With AB,BA verified, the nth A and nth B always belong to the same pair.
        pairs = list(zip(*groups.values(), strict=True))
        comparison = dict(modes=list(groups), pairs=len(pairs), metrics={
            key: metric([(a[key], b[key]) for a, b in pairs]) for key in pairs[0][0]})
    return dict(identity, processes=processes, modes=modes, paired=comparison)
