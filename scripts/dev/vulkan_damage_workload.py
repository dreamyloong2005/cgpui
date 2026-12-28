"""P6 geometry and mixed workload oracle. Never infer swapchain acquisition order."""
from collections import defaultdict, deque


PHASES = ('geometry', 'text', 'image', 'both')


def phase(index):
    # Each ten-frame overlay is followed by ten geometry-only frames.
    step = index % 60
    return PHASES[1 + step // 20 if step % 20 >= 10 else 0]


def full_draws(kind):
    return {'geometry': 147, 'text': 148, 'image': 148, 'both': 149}[kind]


def workload_region(previous, step):
    # Fixed badge shadow: spread 2, offset (2,4), 3*sigma+1 = 19.
    # Round outwards and add one guard pixel. The unchanged overlay
    # covers the framebuffer, but must not contribute to the difference.
    if previous is None or previous == step:
        return 0, 0, 960, 540, 147
    left = 300 + 4 * min(previous, step)
    right = 439 + 4 * max(previous, step)
    columns = (right - 1) // 120 - left // 120 + 1
    return left, 218, right - left, 103, 3 * (2 * columns + 1)


def expected_region(row, last, partial, mixed):
    i = row['i']
    previous = last['i'] % 60 if last and partial else None
    step = i % 60
    if not mixed:
        return workload_region(previous, step)
    kind = phase(i)
    # Only the initial glyph and image populate their respective caches.
    if row['copies'] != int(i in (10, 30)):
        raise ValueError(f'Unexpected mixed upload count at {i}')
    if row['reused'] and (not last or last['copies'] or row['copies'] or phase(last['i']) != kind):
        raise ValueError(f'Unexpected mixed command reuse at {i}')
    # A mixed submission also invalidates this image's previous geometry.
    if kind != 'geometry' or (last and phase(last['i']) != 'geometry'):
        return 0, 0, 960, 540, full_draws(kind)
    return workload_region(previous, step)


def check_recovery(rows):
    """Require each overlay to interrupt and then regain local passes in the measured series."""
    history = defaultdict(lambda: deque(maxlen=4))
    recovered = set()
    for row in rows:
        states = history[row['image']]
        state = 'regional' if row['w'] != 960 else phase(row['i'])
        # Consecutive records of the same overlay form one interruption.
        # Do not collapse full geometry frames: only the first is a seed.
        if state in PHASES[1:] and states and states[-1] == state:
            continue
        states.append(state)
        if (len(states) == 4 and states[0] == states[3] == 'regional' and
                states[1] in PHASES[1:] and states[2] == 'geometry'):
            recovered.add(states[1])
    if recovered != set(PHASES[1:]):
        raise ValueError('Missing per-image mixed recovery after warmup')
