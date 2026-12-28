"""Replay a DX12 queues experiment and check per-process drained resource growth."""
import argparse
import json
from pathlib import Path
import sys

if __package__:
    from .chart_pairs import identity
    from .external_pressure_samples import parse
    from .external_pressure_summary import MODE_ABBA, summarize
else:
    from chart_pairs import identity
    from external_pressure_samples import parse
    from external_pressure_summary import MODE_ABBA, summarize


def replay(directory):
    """Recompute from the raw records. Do not trust a selected set of successful processes."""
    def read(name):
        return json.loads((directory / name).read_text(encoding='utf-8'))

    inputs = read('inputs.json')
    order = inputs['order']
    if (inputs['backend'] != 'dx12' or inputs['surface'] != 'win32' or inputs['allow_software'] is not False
            or not isinstance(order, list) or not 12 <= len(order) <= 200
            or order != MODE_ABBA['queues'] * (len(order) // 4)):
        raise ValueError('Expected at least six complete AB,BA DX12 queue/reuse pairs')
    session = inputs['session']
    if (not isinstance(session, dict) or session.get('session') not in ('locked', 'unlocked')
            or session.get('ac_line') not in (0, 1)):
        raise ValueError('Need a known Windows session and power source')
    runs = []
    for i, mode in enumerate(order, 1):
        stem = f'{i:02}-{mode}'
        raw = directory / (stem + '.log')
        if read(stem + '.json') != dict(exit=0, session=session, raw=identity(raw)):
            raise ValueError(f'Failed or inconsistent process evidence: {stem}')
        runs.append(parse(raw.read_text(encoding='utf-8'), 'dx12', 'win32', mode))
    summary = summarize(runs)
    if read('report.json') != dict(inputs=inputs, summary=summary):
        raise ValueError('Report differs from the complete run')
    return summary


def growth(summary, mode):
    peaks = []
    for process in summary['processes']:
        if process['mode'] != mode:
            continue
        drained = process['memory']['drained']
        def increase(key):
            record = drained[key]
            if record['available'] != drained['samples']:
                raise ValueError(f'Missing drained {key} observations')
            return record['max'] - record['first']
        peaks.append((increase('handles'), increase('local_usage_bytes')))
    if not peaks:
        raise ValueError('No matching samples')
    return peaks


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('directory', type=Path)
    cli.add_argument('mode', choices=['queue', 'reuse'])
    cli.add_argument('--max-handles', type=int, required=True, help='peak increase since warmup')
    cli.add_argument('--max-local-bytes', type=int, required=True, help='peak DXGI local increase since warmup')
    args = cli.parse_args(argv)
    if min(args.max_handles, args.max_local_bytes) < 0:
        cli.error('Resource budgets must be nonnegative')
    try:
        summary = replay(args.directory)
        peaks = growth(summary, args.mode)
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(f'Invalid queue evidence: {error}', file=sys.stderr)
        return 2
    print(f"{summary['adapter']} {args.mode} peak growth (handles, local bytes): {peaks}")
    if any(handles > args.max_handles or local > args.max_local_bytes for handles, local in peaks):
        print('DX12 drained resource budget exceeded', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
