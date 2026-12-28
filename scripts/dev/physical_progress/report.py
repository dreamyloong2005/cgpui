"""Assemble a single review group. No automatic claim of physical provenance."""
from collections import Counter

from .native import read_native
from .session import load_session, verify_file
from .timing import summarize
from .trace import read_trace


def review(session, calibration, trace, capture, build, native):
    group, clock, digest = load_session(session, calibration)
    device = read_native(native, group)
    timing = {k: clock[k] for k in ('sample_hz', 'clock_error_ppm', 'skew_us')}
    verify_file(build, group['sha256']['build'])
    observations = read_trace(trace, group)
    durations = summarize(observations, **timing)
    verify_file(capture, group['sha256']['capture'])
    counts = Counter(row['status'] for row in observations)
    if device['frames'] < 2 * counts['observed']:
        raise ValueError('Too few presented frames for the claimed 25→75 transitions')
    for row, interval in zip(observations, durations['samples'], strict=True):
        row['latency_us'] = interval
    return dict(schema=1, scenario='progress-right-25-75', level='T5-review', physical='unverified',
                session_sha256=digest, group={k: v for k, v in group.items() if k != 'actions'},
                calibration=clock, native=device, attempted=len(observations), observed=counts['observed'],
                failed=counts['failed'], dropped=counts['dropped'], trials=observations,
                percentiles_us=durations['percentiles'])
