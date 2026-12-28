"""Audit six S6 batches on one renderer offline. Check the process exit status separately."""
import argparse
import json
from pathlib import Path
import sys

if __package__:
    from . import scene_heap, scene_watermarks
    from .external_pressure_samples import parse
else:
    import scene_heap
    import scene_watermarks
    from external_pressure_samples import parse


def _delta(start, end):
    return {key: None if value is None or end[key] is None else end[key] - value
            for key, value in start.items()}


def _changes(ends, closed):
    # End of batch 1 is the baseline, never its warmup or the post-teardown sample.
    return dict(drained_ends=scene_watermarks.ranges(ends),
                consecutive_deltas=[_delta(a, b) for a, b in zip(ends, ends[1:])],
                drained_delta=_delta(ends[0], ends[-1]), closed=closed,
                closed_delta=_delta(ends[-1], closed))


def _metrics(row):
    return {key: value for key, value in row.items() if key not in ('platform', 'stage', 'cycle', 'luid')}


def summarize(log, backend, surface, mode, allow_software=False):
    if not isinstance(log, str) or not log:
        raise ValueError('Missing retention output')
    if allow_software and (backend, mode) != ('vulkan', 'inline'):
        raise ValueError('Only inline Vulkan may opt into software')
    lines = log.replace('\r\n', '\n').removesuffix('\n').split('\n')
    if len(lines) < 4 or lines[-1] != 'retention.end batches=6':
        raise ValueError('Expected retention.end batches=6')
    # The only closed checkpoint is shared. Replaying it against every batch
    # makes the pressure parser verify all thirteen DXGI checkpoints against it.
    windows = surface == 'win32'
    closed = lines[-3:-1] if windows else lines[-3:-2]
    body = iter(lines[1:-3])
    identity = None
    batches, heap = [], []
    for index in range(1, 7):
        if next(body, None) != f'retention.batch index={index}':
            raise ValueError(f'Expected retention batch {index}')
        block = [lines[0]]
        for line in body:
            block.append(line)
            if line.startswith('pressure.end '):
                break
        else:
            raise ValueError(f'Missing pressure.end in batch {index}')
        run = parse('\n'.join(block + closed), backend, surface, mode, allow_software)
        memory = run['memory']
        current = {key: run[key] for key in ('backend', 'mode', 'adapter', 'software', 'width', 'height')}
        current.update(surface=surface, platform=memory[0]['platform'], luid=memory[0].get('luid'))
        if windows and current['luid'] is None:
            raise ValueError('Windows retention requires adapter LUID')
        if identity is not None and current != identity:
            raise ValueError(f'Changed device or framebuffer in batch {index}')
        identity = current
        batches.append(dict(index=index, first_drained=_metrics(memory[0]), last_drained=_metrics(memory[-2])))
        if not windows:
            heap.append(scene_heap.sample(next(body, ''), 'drained', index)[0])
    if next(body, None) is not None:
        raise ValueError('Unexpected records before renderer retirement')
    report = dict(identity, batches=batches, **_changes([b['last_drained'] for b in batches], _metrics(memory[-1])))
    if not windows:
        # Keep smaps_rollup and /proc/self/status RSS separate, not simultaneous measurements.
        final = scene_heap.sample(lines[-2], 'closed', 6)[0]
        report['heap'] = dict(drained=heap, **_changes(heap, final))
    return report


def main(argv=None):
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('log', type=Path)
    cli.add_argument('backend', choices=('dx12', 'vulkan'))
    cli.add_argument('surface', choices=('win32', 'x11', 'wayland'))
    cli.add_argument('mode', choices=('inline', 'queue', 'reuse'))
    cli.add_argument('--allow-software', action='store_true')
    args = cli.parse_args(argv)
    try:
        report = summarize(args.log.read_text(encoding='utf-8-sig'), args.backend, args.surface,
                           args.mode, args.allow_software)
    except (OSError, ValueError) as error:
        cli.error(f'{args.log}: {error}')
    print(json.dumps(report, indent=2, allow_nan=False))


if __name__ == '__main__':
    sys.exit(main())
