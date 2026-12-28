"""Interval arithmetic for a single, uniformly sampled common-clock capture."""

MILLION = 1_000_000


def summarize(observations, *, sample_hz, clock_error_ppm, skew_us) -> dict:
    """Return aligned microsecond intervals, not a verdict on the source of the data.

    Each transition is bracketed by adjacent samples, so subtracting the two
    event intervals gives delta_ticks +/- one tick. The clock error bounds
    frequency, not period. The skew bounds the *relative* channel offset.
    """
    for name, value, low, high in (('sample_hz', sample_hz, 1, 10_000_000),
                                   ('clock_error_ppm', clock_error_ppm, 0, MILLION - 1),
                                   ('skew_us', skew_us, 0, MILLION)):
        if type(value) is not int or not low <= value <= high:
            raise ValueError(f'{name} must be an integer in [{low}, {high}]')
    if not isinstance(observations, list):
        raise ValueError('Expected an observation list for one capture')

    fastest = sample_hz * (MILLION + clock_error_ppm)
    slowest = sample_hz * (MILLION - clock_error_ppm)

    def interval(ticks):
        # Exact integer arithmetic: round the centre half up and the bounds out.
        estimate = (ticks * MILLION + sample_hz // 2) // sample_hz
        lower = (ticks - 1) * MILLION**2 // fastest - skew_us
        upper = ((ticks + 1) * MILLION**2 + slowest - 1) // slowest + skew_us
        return dict(estimate_us=estimate, lower_us=max(0, lower), upper_us=upper)

    samples, valid = [], []
    for row in observations:
        if not isinstance(row, dict) or row.get('status') not in ('observed', 'failed', 'dropped'):
            raise ValueError('Unknown observation status')
        if row['status'] != 'observed':
            samples.append(None)
            continue
        ticks = row.get('delta_ticks')
        if type(ticks) is not int or ticks < 0:
            raise ValueError('Observed actions require a non-negative integer delta_ticks')
        samples.append(interval(ticks))
        valid.append(ticks)

    percentiles = None
    if len(valid) >= 50:
        # Bounds are monotone in ticks within this one calibration group.
        valid.sort()
        percentiles = {f'p{p}': interval(valid[(p * len(valid) - 1) // 100]) for p in (50, 95)}
    return dict(samples=samples, percentiles=percentiles)
