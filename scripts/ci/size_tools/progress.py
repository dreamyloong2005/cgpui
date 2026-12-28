"""Validate the R0 progress scenario, then summarize nearest-rank percentiles."""
from math import ceil, isfinite


def percentiles(values):
    ordered = sorted(values)
    return {f'p{p}': ordered[ceil(len(ordered) * p / 100) - 1] for p in (50, 95, 99)}


def read_trace(text, requested, warmup, samples):
    """Decode progress-v1 and difference adjacent timestamps before any filtering."""
    lines = text.splitlines()
    if samples < 1 or warmup < 0 or len(lines) != 2 + warmup + samples:
        raise ValueError('Incomplete or unexpected progress frame count')
    header, name = lines[0].split('\t', 1)
    tag, backend, software, vendor, luid, width, height, scale = header.split()
    if tag != 'progress-v1' or backend not in ('dx12', 'vulkan', 'metal') or backend != requested:
        raise ValueError(f'Unexpected probe/backend: {tag} {backend}, expected {requested}')
    width, height, scale = map(float, (width, height, scale))
    if (software not in ('0', '1') or int(vendor) < 0 or int(luid) < 0
            or (width, height) != (400, 240) or not isfinite(scale) or scale <= 0):
        raise ValueError('Invalid adapter or viewport')
    previous = 0
    rows = []
    for index, line in enumerate(lines[1:]):
        elapsed, calls, size, commands, percent, *metrics = map(int, line.split())
        if (elapsed <= previous or min(calls, size) < 0 or commands < 1
                or len(metrics) not in (0, 4) or any(n < 0 for n in metrics)
                or (rows and len(rows[0]) != 4 + len(metrics))
                or percent != (75 if index % 2 else 25)):
            raise ValueError(f'Invalid progress frame {index}: {line}')
        rows.append((elapsed - previous, calls, size, commands, *metrics))
        previous = elapsed
    return dict(backend=backend, software=bool(int(software)), vendor_id=int(vendor),
                adapter_name=name, adapter_luid=int(luid), screen=dict(width=width, height=height, scale=scale),
                warmup=warmup, samples=samples), rows


def parse_trace(text, requested, warmup, samples):
    identity, rows = read_trace(text, requested, warmup, samples)
    intervals, calls, sizes, commands, *extra = zip(*rows[1 + warmup:])
    fields = ('backend_ns', 'queue_submission_ns', 'glyph_image_upload_bytes', 'draws')
    renderer = dict(zip(fields, map(percentiles, extra))) if extra else None
    if renderer:
        renderer['steady_upload_total_bytes'] = sum(extra[2])
        renderer['steady_frames_with_upload'] = sum(n > 0 for n in extra[2])
    return dict(identity, renderer=renderer, first_present_ns=rows[0][0],
                interval_ns=percentiles(intervals), new_calls=percentiles(calls),
                new_bytes=percentiles(sizes), submitted_commands=percentiles(commands))
