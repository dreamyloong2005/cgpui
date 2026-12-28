"""Check one completed lab_maps_pressure log. Verify the producer's exit separately."""
import argparse
import json
import math
from pathlib import Path
import re
from statistics import median


SAMPLES = {
    'windows': ('working_set_bytes', 'private_commit_bytes', 'handles'),
    'linux': ('rss_bytes', 'rss_anon_bytes', 'fds'),
    'macos': ('resident_bytes', 'physical_footprint_bytes'),
}
TILE = 256 * 256 * 4


def fields(line, kind):
    head, *parts = line.split()
    result = {}
    for part in parts:
        key, _, value = part.partition('=')
        if not key or not value or key in result:
            raise ValueError(f'bad or duplicate field: {part}')
        result[key] = value
    if head != kind:
        raise ValueError(f'expected {kind}, got {head}')
    return result


def counts(row, names):
    if set(row) != set(names) or any(not re.fullmatch('[0-9]{1,20}', v) for v in row.values()):
        raise ValueError(f'expected integer fields: {names}')
    return {k: int(v) for k, v in row.items()}


def check(lines):
    batches = (len(lines) - 3) // 2
    if not 1 <= batches <= 4096 or len(lines) != 2 * batches + 3:
        raise ValueError('expected one complete run of 1–4096 batches')
    platform = fields(lines[0], 'scene3d.process').get('platform')
    if platform not in SAMPLES:
        raise ValueError('unknown platform')

    def sample(line, stage, cycle):
        row = fields(line, 'scene3d.process')
        if (row.pop('platform', None) != platform or row.pop('stage', None) != stage or
                row.pop('cycle', None) != str(cycle)):
            raise ValueError(f'expected {platform} sample {stage} {cycle}')
        return counts(row, SAMPLES[platform])

    first = sample(lines[0], 'map-start', 0)
    live, stale_bytes, wakeups = [], 0, 0
    for i in range(1, batches + 1):
        live.append(sample(lines[2*i-1], 'map-live', i))
        steps = 16*i
        expected = dict(batch=i, steps=steps, started=22*steps, stale=2*steps, resident=32*TILE,
                        evicted=20*steps-32, hits=12*steps, uploads=6*steps, tasks=0, groups=1,
                        peak_queued=16, peak_active=2)
        row = counts(fields(lines[2*i], 'map.route'), [*expected, 'stale_bytes', 'wakeups'])
        delta = row['stale_bytes'] - stale_bytes
        if (not expected.items() <= row.items() or not 0 <= delta <= 32*TILE or
                delta % TILE or row['wakeups'] < wakeups):
            raise ValueError(f'inconsistent route at batch {i}')
        stale_bytes, wakeups = row['stale_bytes'], row['wakeups']
    closed = sample(lines[-2], 'map-closed', batches)
    end = fields(lines[-1], 'map.pressure')
    timings = {}
    for key in ('dispose_us', 'close_to_idle_us', 'elapsed_ms'):
        value = float(end.pop(key, 'nan'))
        if not math.isfinite(value) or value < 0:
            raise ValueError(f'invalid {key}')
        timings[key] = value
    if (end != dict(batches=str(batches), worker_jobs=str(352*batches+2), tasks='0', groups='0',
                    provider='released', gpu='0') or timings['dispose_us'] > timings['close_to_idle_us']
            or timings['elapsed_ms'] <= 0):
        raise ValueError('incomplete closure')
    span = min(256, batches // 2 or 1)
    metrics = {}
    for name in SAMPLES[platform]:
        values = [s[name] for s in live]
        metrics[name] = dict(initial=first[name], first_median=median(values[:span]),
                             last_median=median(values[-span:]), minimum=min(values),
                             maximum=max(values), closed=closed[name])
    return dict(platform=platform, batches=batches, median_window=span,
                samples=metrics, route=row, timings=timings)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    args = parser.parse_args()
    try:
        with args.log.open('rb') as source:
            data = source.read(4*1024*1024 + 1)
        if len(data) > 4*1024*1024:
            raise ValueError('log exceeds 4 MiB')
        print(json.dumps(check(data.decode('ascii').splitlines()), indent=2))
    except (ValueError, OSError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
