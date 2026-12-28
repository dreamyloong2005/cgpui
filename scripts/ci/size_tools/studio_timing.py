"""Platform-neutral Studio sampling, launch rotation and pre-readback metrics."""
from decimal import Decimal
from hashlib import sha256 as digest
import re
from statistics import median

from .progress import percentiles

METRICS = ('first_data_ms', 'first_pdf_ms', 'field_ready_ms')


def stages(text):
    """Allow interleaved slow-frame diagnostics, never reuse their total_ms."""
    boundary, separator, _ = text.partition('marker_pixels=')
    if not separator:
        raise ValueError('Missing Studio readback boundary')
    values, cursor = {}, 0
    for key in METRICS:
        if text.count(key + '=') != 1:
            raise ValueError(f'Expected exactly one {key}')
        match = re.compile(r'(?<!\S)' + key + r'=([0-9]+(?:\.[0-9]+)?(?:e[+-]?[0-9]+)?)(?!\S)').search(
            boundary, cursor)
        if match is None or not 0.000001 <= float(match[1]) < 90_000:
            raise ValueError(f'Missing, misplaced or invalid Studio timing: {key}')
        values[key] = float(match[1])
        cursor = match.end()
    return values


def _check(exe, sha256, expected):
    if (exe.name != expected or not exe.is_absolute() or exe.resolve(strict=True) != exe
            or not exe.is_file() or digest(exe.read_bytes()).hexdigest() != sha256):
        raise ValueError(f'Invalid or changed Studio timing program: {exe}')


def summarize(programs, runs, field, unit):
    """Nearest-rank percentiles and median absolute deviation; exclude warm-up round zero."""
    variants, review = {}, []
    baseline = next(iter(programs))
    for name in programs:
        values = [r[field] for r in runs if r['round'] and r['variant'] == name]
        stats = percentiles(values)
        center = median(values)
        variants[name] = stats
        stats[f'mad_{unit}'] = median(abs(v - center) for v in values)
        before = variants[baseline]['p95']
        # Avoid rounding an exact 5% decimal threshold up into a review.
        reference = Decimal(str(before))
        delta = Decimal(str(stats['p95'])) - reference
        stats[f'p95_delta_{unit}'] = int(delta) if unit == 'ns' else float(delta)
        stats['p95_delta_pct'] = float(100 * delta / reference)
        if 100 * delta > 5 * reference:
            review.append(name)
    return variants, review


def interleave(programs, folder, samples, expected, run, *, check_host=None, create_home=False):
    """Use one warm-up per variant; rotate the first process each measured round."""
    names = list(programs)
    if len(names) < 2 or type(samples) is not int or not 1 <= samples <= 1000:
        raise ValueError('Expected a baseline and candidates, with 1..1000 launches per program')
    for name, (exe, sha256) in programs.items():
        if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9_.-]*', name):
            raise ValueError('Invalid Studio timing variant name')
        _check(exe, sha256, expected)
    folder.mkdir()
    if create_home:
        (folder / 'home').mkdir()
    runs = []
    for index in range(samples + 1):
        if check_host is not None:
            check_host()
        offset = (index - 1) % len(names) if index else 0
        for slot, name in enumerate(names[offset:] + names[:offset]):
            log = folder / f'{index:04d}-{slot:02d}-{name}.txt'
            row = run(*programs[name], log)
            runs.append(dict(variant=name, round=index, **row))
    for program in programs.values():
        _check(*program, expected)
    return runs
