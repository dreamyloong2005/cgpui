"""Audit Linux cycles stdout/heap pairs from the same run. Check exit codes and pairing separately."""
import argparse
import json
from pathlib import Path
import sys

if __package__:
    from . import scene_watermarks as watermarks
else:
    import scene_watermarks as watermarks


RSS = ('rss_bytes', 'rss_anon_bytes')
METRICS = RSS + ('arena_bytes', 'uordblks_bytes', 'fordblks_bytes', 'hblkhd_bytes')


def sample(line, stage, cycle):
    label = f'scene3d.heap stage={stage} cycle={cycle}'
    row = watermarks.fields(line, label)
    values = {key: watermarks.number(row, key) for key in METRICS}
    result = watermarks.number(row, 'trim_result') if stage == 'after_trim' else None
    if row or result not in (None, 0, 1):
        raise ValueError(f'unexpected heap fields or trim result at {label}')
    if values['rss_anon_bytes'] > values['rss_bytes'] or any(values[key] % 1024 for key in RSS):
        raise ValueError(f'inconsistent smaps_rollup values at {label}')
    if values['arena_bytes'] != values['uordblks_bytes'] + values['fordblks_bytes']:
        raise ValueError(f'inconsistent mallinfo2 arena at {label}')
    return values, result


def compare_rss(stdout, samples):
    # /proc/self/status and smaps_rollup are separate, non-atomic reads.
    # Equal readings neither identify a process nor authenticate a pair.
    process = [watermarks.fields(line.strip(), 'scene3d.process')
               for line in stdout.splitlines()
               if line.strip().startswith(('scene3d.process stage=closed ', 'scene3d.process stage=idle '))]
    comparison = dict(samples=len(samples))
    for key in RSS:
        gaps = [abs(row[key] - int(other[key])) for row, other in zip(samples, process, strict=True)]
        comparison[key] = dict(different=sum(gap != 0 for gap in gaps), max_abs_delta=max(gaps))
    return comparison


def delta(start, end):
    return {key: end[key] - start[key] for key in METRICS}


def summarize(stdout, heap):
    run = watermarks.summarize(stdout)
    if run['scenario'] != 'cycles' or run['platform'] != 'linux':
        raise ValueError('expected Linux scene3d.cycles stdout')
    count = run['cycles']
    lines = heap.splitlines()
    if len(lines) != count + 2:
        raise ValueError(f'expected {count} closed rows and two trim rows')
    closed = [sample(line, 'closed', i)[0] for i, line in enumerate(lines[:count], 1)]
    before, _ = sample(lines[-2], 'before_trim', count)
    after, result = sample(lines[-1], 'after_trim', count)
    return dict(run, first_closed=closed[0], last_closed=closed[-1],
                closed_delta=delta(closed[0], closed[-1]), idle_delta=delta(closed[-1], before),
                before_trim=before, after_trim=after, trim_delta=delta(before, after), trim_result=result,
                rss_comparison=compare_rss(stdout, closed + [before]))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('files', type=Path, nargs='+', help='cycles.log cycles.heap [cycles.log cycles.heap ...]')
    files = parser.parse_args(argv).files
    if len(files) % 2:
        parser.error('provide one stdout log and one heap log per process')
    reports = []
    for log, heap in zip(files[::2], files[1::2]):
        try:
            report = summarize(log.read_text(encoding='utf-8-sig'), heap.read_text(encoding='utf-8-sig'))
            reports.append(dict(log=str(log), heap=str(heap), **report))
        except (ValueError, OSError) as exc:
            parser.error(f'{log} + {heap}: {exc}')
    print(json.dumps(reports, indent=2, allow_nan=False))


if __name__ == '__main__':
    sys.exit(main())
