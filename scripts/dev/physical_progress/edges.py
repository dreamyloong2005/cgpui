"""Classify one common-clock sequence of key and optical annotations, not its provenance."""


def _quality(samples):
    previous = reason = None
    # Validate every row, even when an earlier sample already disqualifies the trial.
    for row in samples:
        if not isinstance(row, tuple) or len(row) != 3:
            raise ValueError('Expected (tick, key, color) samples')
        tick, key, color = row
        if (type(tick) is not int or tick < 0 or type(key) is not str or type(color) is not str
                or key not in ('up', 'down', 'unknown') or color not in ('blue', 'green', 'unknown')):
            raise ValueError('Invalid sample tick or annotation')
        if previous is not None and tick != previous + 1:
            reason = 'discontinuous_ticks'
        if key == 'unknown' or color == 'unknown':
            reason = reason or 'unknown_sample'
        previous = tick
    return reason


def analyze(samples, *, window_ticks):
    """Require two initial up/blue samples and one press, optionally followed by release.

    The first green tick must be in [press, press + window_ticks], even if
    confirmation comes later. Equal ticks mean zero *sample intervals*. A
    missing endpoint or confirmation is dropped, but a complete blue window,
    late response or return to blue is a failed action. Any gap, unknown or
    second press invalidates the entire sequence, including its trailing samples.
    """
    if not isinstance(samples, list) or type(window_ticks) is not int or window_ticks <= 0:
        raise ValueError('Expected a sample list and a positive integer window')
    problem = _quality(samples)
    if problem:
        return dict(status='dropped', reason=problem)
    if len(samples) < 2 or any(row[1:] != ('up', 'blue') for row in samples[:2]):
        return dict(status='dropped', reason='missing_baseline')

    press = green = None
    released = reverted = False
    for tick, key, color in samples:
        if key == 'down':
            if released:
                return dict(status='dropped', reason='repeated_key')
            if press is None:
                press = tick
        elif press is not None:
            released = True
        if green is None and color == 'green':
            green = tick
        elif green is not None and color == 'blue':
            reverted = True

    if press is None:
        return dict(status='dropped', reason='missing_key')
    last_tick = samples[-1][0]
    if green is None:
        if last_tick - press < window_ticks:
            return dict(status='dropped', reason='window_truncated', key_tick=press)
        return dict(status='failed', reason='no_response', key_tick=press)
    edges = dict(key_tick=press, green_tick=green)
    if green < press:
        return dict(status='dropped', reason='green_before_key', **edges)
    if green - press > window_ticks:
        return dict(status='failed', reason='late_response', **edges)
    if reverted:
        return dict(status='failed', reason='color_reverted', **edges)
    if green == last_tick:
        return dict(status='dropped', reason='green_unconfirmed', **edges)
    return dict(status='observed', reason='blue_to_green', delta_ticks=green - press, **edges)
