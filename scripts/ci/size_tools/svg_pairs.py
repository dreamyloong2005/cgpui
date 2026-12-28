"""Summarize one workload/backend. Differences are archive minus Release, not release gates."""
from statistics import median

from .progress import percentiles

VARIANTS = ('release', 'archive')
START = ('first_present_ns', 'launch_to_present_ns', 'elapsed_ns')
STEADY = ('interval_ns', 'frame_ns', 'paint_ns', 'submit_ns', 'upload_bytes')


def _validate(runs):
    groups = {'start': [], 'steady': []}
    frames = None
    for run in runs:
        if not isinstance(run, dict) or run.get('mode') not in ('start', 'steady'):
            raise ValueError('Expected a launch or steady SVG run')
        group = groups[run['mode']]
        pair, side = divmod(len(group), 2)
        variant = VARIANTS[side ^ (pair % 2)]  # AB, BA, AB, ...
        if type(run.get('pair')) is not int or run['pair'] != pair + 1 or run.get('variant') != variant:
            raise ValueError(f"Expected {run['mode']} pair {pair + 1}, {variant}")
        for metric in START if run['mode'] == 'start' else ('first_present_ns', 'elapsed_ns'):
            if type(run.get(metric)) is not int or run[metric] <= 0:
                raise ValueError(f'Invalid {metric}')
        if run['mode'] == 'start' and not run['first_present_ns'] <= run['launch_to_present_ns'] <= run['elapsed_ns']:
            raise ValueError('Expected in-app first frame within launch and process durations')
        if run['mode'] == 'steady':
            for metric in STEADY:
                values = run.get(metric)
                minimum = int(metric == 'interval_ns')
                if (not isinstance(values, list) or not values or
                        any(type(n) is not int or n < minimum for n in values)):
                    raise ValueError(f'Invalid samples for {metric}')
                if frames is not None and len(values) != frames:
                    raise ValueError('Unequal steady sample counts')
                frames = len(values)
        group.append(run)
    for mode, group in groups.items():
        if not group or len(group) % 2:
            raise ValueError(f'Missing or incomplete {mode} pair')
    return groups['start'], groups['steady'], frames


def _mad(values):
    center = median(values)
    return median(abs(n - center) for n in values)


def _paired(release, archive):
    """One observation per launch, or one P95 per steady run. MAD is in original units."""
    deltas = [b - a for a, b in zip(release, archive, strict=True)]
    # Do not drop pairs with zero baselines to compute a selectively biased ratio.
    pct = median(d * 100 / a for d, a in zip(deltas, release)) if all(release) else None
    return dict(median_delta=median(deltas), median_pct=pct,
                lower=sum(d < 0 for d in deltas), equal=deltas.count(0), higher=sum(d > 0 for d in deltas),
                release_mad=_mad(release), archive_mad=_mad(archive), delta_mad=_mad(deltas))


def _metric(group, metric):
    # Validation established equal sample counts. Pooled percentiles and
    # per-pair differences describe different populations; report both.
    result, observations = {}, {}
    for variant in VARIANTS:
        values = [run[metric] for run in group if run['variant'] == variant]
        if metric in STEADY:
            result[variant] = percentiles(n for row in values for n in row)
            observations[variant] = [percentiles(row) for row in values]
        else:
            result[variant] = percentiles(values)
            observations[variant] = values
    if metric in STEADY:
        result['by_pair'] = [dict(pair=i + 1, release=a, archive=b)
                             for i, (a, b) in enumerate(zip(observations['release'], observations['archive']))]
        observations = {variant: [row['p95'] for row in rows] for variant, rows in observations.items()}
    result['paired'] = _paired(**observations)
    baseline = result['release']['p95']
    delta = result['archive']['p95'] - baseline
    result.update(p95_delta=delta, p95_delta_pct=(delta * 100 / baseline if baseline else None))
    return result


def summarize(runs: list[dict]) -> dict:
    """Check sample counts only; the caller verifies warm-up, hardware, power and scenario identity."""
    start, steady, frames = _validate(runs)
    result = dict(start_pairs=len(start) // 2, steady_pairs=len(steady) // 2, frames_per_run=frames,
                  short_run=len(start) < 60 or len(steady) < 10 or frames < 1200,
                  start={key: _metric(start, key) for key in START},
                  steady={key: _metric(steady, key) for key in STEADY})
    result['review'] = [f'{mode}.{key}' for mode in ('start', 'steady')
                        for key, row in result[mode].items()
                        if any(p is not None and p > 5 for p in (row['p95_delta_pct'], row['paired']['median_pct']))]
    return result
