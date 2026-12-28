"""Validate H1 save latency against both windows' post-removal frames."""
import re

BASELINE = re.compile(r'baseline revision=([1-9]\d*) frame=([1-9]\d*) other_frame=([1-9]\d*) trace=off')
SAMPLE = re.compile(r'sample=([1-9]\d*) revision=([1-9]\d*) us=([1-9]\d*) frame=([1-9]\d*) other_frame=([1-9]\d*)')
SUMMARY = re.compile(r'two-window observed p50_us=([1-9]\d*) p95_us=([1-9]\d*)')


def audit_timings(lines, revision):
    if len(lines) != 52:
        raise ValueError('Expected a baseline, 50 H1 measurements and a summary')
    start = BASELINE.fullmatch(lines[0])
    if not start or int(start[1]) != revision:
        raise ValueError('Timing must follow successful removal with the timeline off')
    a, b = int(start[2]), int(start[3])
    samples = []
    for index, line in enumerate(lines[1:-1], 1):
        row = SAMPLE.fullmatch(line)
        if (not row or int(row[1]) != index or int(row[2]) != revision + index
                or int(row[4]) <= a or int(row[5]) <= b):
            raise ValueError(f'Missing or stale two-window H1 save at sample {index}')
        a, b = int(row[4]), int(row[5])
        samples.append(dict(revision=revision + index, us=int(row[3]), a=a, b=b))
    times = sorted(sample['us'] for sample in samples)
    summary = SUMMARY.fullmatch(lines[-1])
    if not summary or (int(summary[1]), int(summary[2])) != (times[24], times[47]):
        raise ValueError('Wrong H1 percentiles')
    return dict(baseline=dict(revision=revision, a=int(start[2]), b=int(start[3])),
                timeline='off', samples=samples, p50_us=times[24], p95_us=times[47])
