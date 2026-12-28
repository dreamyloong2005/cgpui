"""R0 version pairs at fixed workload: candidate minus baseline, never pooled frames."""
from statistics import median

if __package__:
    from . import static_theme_admission as admission, static_theme_samples as samples
else:
    import static_theme_admission as admission
    import static_theme_samples as samples


_ROLES = ('baseline', 'candidate')


def launches(pairs):
    """AB then BA within EACH workload; each executable still sees the R0 order."""
    if type(pairs) is not int or not 6 <= pairs <= 30 or pairs % 2:
        raise ValueError('Expected an even 6..30 pairs per workload')
    return [(role, mode) for i, mode in enumerate(samples.ORDER * (pairs // 2))
            for role in (_ROLES if i % 4 < 2 else _ROLES[::-1])]


def validate_run(run):
    """Additional restrictions for a parsed Windows version-comparison log."""
    if run['backend'] not in ('dx12', 'vulkan') or run['software'] or not run['luid']:
        raise ValueError('Expected a hardware Windows adapter with a nonzero LUID')
    for row in run['samples']:
        if (row['commands'], row['draws'], row['uploads']) != (1001, 1001, 0):
            raise ValueError(f"Static theme work changed at frame {row['i']}")


def _compare(pairs):
    if not pairs:
        return {}
    result = {}
    for key in pairs[0][0]:
        a = [left[key] for left, _ in pairs]
        b = [right[key] for _, right in pairs]
        result[key] = dict(baseline_median=median(a), candidate_median=median(b),
                           **samples.paired(a, b, label='candidate'))
    return result


def _mode(processes, mode):
    groups = [[p for p in processes if p['role'] == role and p['mode'] == mode] for role in _ROLES]
    pairs = list(zip(*groups, strict=True))
    first = _compare([tuple({k: v for k, v in p.items() if k.startswith('first_frame_')}
                            for p in pair) for pair in pairs])
    metrics = {phase: _compare([(a['metrics'][phase], b['metrics'][phase]) for a, b in pairs])
               for phase in ('all', 'odd', 'even')}
    # Match before dropping unavailable strata. A missing bucket is neither zero
    # nor a reason to pair with the next process. Index within this mode, from 0.
    attempts = {}
    for bucket in ('one', 'two'):
        matched = {}
        for index, pair in enumerate(pairs):
            a, b = (p['admission'][bucket]['median'] for p in pair)
            if a is not None and b is not None:
                matched[index] = (a, b)
        attempts[bucket] = dict(matched_pairs=len(matched), pair_indices=list(matched),
                                metrics=_compare(list(matched.values())))
    return dict(first_frame=first, metrics=metrics, attempts=attempts)


def summarize(runs):
    """Use the original R0 validation, parity boundaries and per-process quantiles."""
    if not isinstance(runs, list) or len(runs) % 4:
        raise ValueError('Incomplete static theme version pairs')
    count = len(runs) // 4
    order = launches(count)
    groups = {role: [] for role in _ROLES}
    for (role, mode), run in zip(order, runs, strict=True):
        if not isinstance(run, dict) or run.get('mode') != mode:
            raise ValueError('Unexpected static theme workload order')
        groups[role].append(run)
    identity = None
    results = {}
    for role, group in groups.items():
        summary = samples.summarize(group)
        for run in group:
            validate_run(run)
        if identity is not None and identity != summary['identity']:
            raise ValueError('Version adapter, scale or workload mismatch')
        identity = summary['identity']
        results[role] = iter(zip(summary['processes'], admission.describe(group)['processes'], strict=True))
    processes = []
    for role, _ in order:
        process, strata = next(results[role])
        processes.append(dict(process, role=role, admission=strata))
    return dict(pairs_per_mode=count, identity=identity, processes=processes,
                long_interval_threshold_ns=summary['long_interval_threshold_ns'],
                modes={mode: _mode(processes, mode) for mode in samples.ORDER[:2]})
