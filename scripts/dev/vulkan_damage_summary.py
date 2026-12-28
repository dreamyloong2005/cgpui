"""Paired P6 telemetry; don't pool frames across processes or infer a release decision."""
from statistics import median

if __package__:
    from .vulkan_damage_workload import PHASES, phase
    from .vulkan_damage_samples import COMMON, TIMING, validate
else:
    from vulkan_damage_workload import PHASES, phase
    from vulkan_damage_samples import COMMON, TIMING, validate


ABBA = ('full', 'partial', 'partial', 'full')
_TIMES = ('gpu', 'record', 'prepare', 'submit', 'wait', 'acquire', 'present', 'wall', 'interval')
_LONG_NS = 16_670_000


def timing_metrics(rows, names, *, mixed=False):
    metrics = dict(long_interval_ratio=sum(row['interval_ns'] > _LONG_NS for row in rows) / len(rows))
    for name in names:
        ordered = sorted(row[name + '_ns'] for row in rows)
        for p in (50, 95, 99):
            metrics[f'{name}_p{p}_ns'] = ordered[(len(ordered) * p - 1) // 100]
    if mixed:
        for kind in PHASES:
            group = [row for row in rows if phase(row['i']) == kind]
            metrics[kind + '_frames'] = len(group)
            metrics.update({kind + '_' + key: value for key, value in timing_metrics(group, names).items()})
    return metrics


def _process(run):
    rows = run['samples'][run['warmup']:]
    pixels = run['width'] * run['height']
    areas = [row['w'] * row['h'] for row in rows]
    metrics = dict(
        partial_frames=sum(area < pixels for area in areas),
        updated_pixels=sum(areas), area_ratio=sum(areas) / (pixels * len(rows)),
        reused_frames=sum(row['reused'] for row in rows))
    for key in ('copies', 'map_bytes', 'draws'):
        metrics[key] = sum(row[key] for row in rows)
    for key in ('private_bytes', 'local_bytes', 'nonlocal_bytes'):
        metrics['sampled_peak_' + key] = max(row[key] for row in rows)
    metrics.update(timing_metrics(rows, _TIMES, mixed='mixed' in run))
    return dict(mode=run['mode'], metrics=metrics)


def _spread(values):
    center = median(values)
    return dict(min=min(values), max=max(values), median=center,
                mad=median(abs(value - center) for value in values))


def _paired(full, partial):
    deltas = [b - a for a, b in zip(full, partial, strict=True)]
    pct = [100 * delta / base for delta, base in zip(deltas, full, strict=True) if base]
    # A decrease in area and a decrease in reuse have different meanings.
    return dict(deltas=deltas, delta=_spread(deltas),
                median_change_pct=median(pct) if len(pct) == len(full) else None,
                partial_lower=sum(d < 0 for d in deltas), partial_higher=sum(d > 0 for d in deltas),
                equal=deltas.count(0))


def summarize(verification, runs):
    return summarize_pairs(verification, runs, ABBA, TIMING, validate, _process)


def summarize_pairs(verification, runs, order, fields, validate_run, process):
    """Supply verified pixels and an even number of >=6 pairs in physical launch order."""
    mixed = isinstance(verification, dict) and 'mixed' in verification
    validate(verification, 'verify', mixed=mixed)
    if mixed:
        fields = fields | {'mixed'}
    if not isinstance(runs, list) or len(runs) < 12 or len(runs) % 4:
        raise ValueError('Need at least six complete, balanced AB/BA pairs')
    identity = None
    processes = []
    for i, run in enumerate(runs):
        validate_run(run, order[i % 4], mixed=mixed)
        header = {key: run[key] for key in sorted(fields)}
        if (identity is not None and identity != header) or any(run[key] != verification[key] for key in COMMON):
            raise ValueError('Device, measurement configuration or workload changed across processes')
        identity = header
        processes.append(process(run))

    full, partial = order[:2]
    modes = {full: {}, partial: {}}
    comparisons = {}
    for key in processes[0]['metrics']:
        # With AB/BA enforced, the nth full and nth partial process form a pair.
        groups = {mode: [p['metrics'][key] for p in processes if p['mode'] == mode] for mode in modes}
        for mode, values in groups.items():
            modes[mode][key] = _spread(values)
        comparisons[key] = _paired(groups[full], groups[partial])
    return dict(verification=verification, identity=identity, processes=processes,
                long_interval_threshold_ns=_LONG_NS, modes=modes,
                paired=dict(pairs=len(runs) // 2, metrics=comparisons))
