"""Describe retry strata in replayed R0 logs. This is not a timing attribution."""
from statistics import median

if __package__:
    from .static_theme_samples import steady_rows
else:
    from static_theme_samples import steady_rows


_COSTS = ('calls', 'bytes', 'interval_ns')


def _bucket(rows):
    costs = {k: median(r[k] for r in rows) for k in _COSTS} if rows else None
    return dict(frames=len(rows), dark_frames=sum(r['dark'] for r in rows), median=costs)


def _process(run):
    rows = steady_rows(run)
    one = _bucket([r for r in rows if r['attempts'] == 1])
    two = _bucket([r for r in rows if r['attempts'] == 2])
    more = _bucket([r for r in rows if r['attempts'] > 2])
    # Compare only exactly one extra attempt, with identical reported work.
    # A missing stratum is not a zero cost. Never pool frames across processes.
    work = {(r['commands'], r['draws'], r['uploads']) for r in rows if r['attempts'] <= 2}
    delta = None
    if one['frames'] and two['frames'] and len(work) == 1:
        delta = {k: two['median'][k] - one['median'][k] for k in _COSTS}
    return dict(mode=run['mode'], one=one, two=two, more=more,
                work_variation=len(work) > 1, two_minus_one=delta)


def describe(runs):
    """Input is one fully validated campaign, in original process order."""
    processes = [_process(run) for run in runs]
    modes = {}
    for mode in ('stable', 'alternate'):
        group = [p for p in processes if p['mode'] == mode]
        matched = [p['two_minus_one'] for p in group if p['two_minus_one'] is not None]
        center = {k: median(d[k] for d in matched) for k in _COSTS} if matched else None
        modes[mode] = dict(processes=len(group), matched=len(matched), median_two_minus_one=center)
    return dict(processes=processes, modes=modes)
