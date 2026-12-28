"""P6 return-time control: no Vulkan interposition, timestamp or memory sampler."""
if __package__:
    from .vulkan_damage_workload import full_draws, phase, workload_region
    from .vulkan_damage_samples import COMMON, check_fields, read_record, records
    from .vulkan_damage_summary import ABBA, summarize_pairs, timing_metrics
else:
    from vulkan_damage_workload import full_draws, phase, workload_region
    from vulkan_damage_samples import COMMON, check_fields, read_record, records
    from vulkan_damage_summary import ABBA, summarize_pairs, timing_metrics


ORDER = tuple('plain-' + name for name in ABBA)
_HEADER = COMMON | {'frames', 'warmup'}
_FRAME = frozenset(('i', 'draws', 'wall_ns', 'interval_ns'))


# No image index in this protocol. Reject impossible results without
# assuming the driver's acquisition order or a fixed swapchain size.
def _possible(i, mixed):
    if mixed and phase(i) != 'geometry':
        return {full_draws(phase(i))}
    return {147} | {workload_region(j, i % 60)[4] for j in range(min(i, 60))
                    if not mixed or phase(j) == 'geometry'}


_POSSIBLE = {mixed: tuple(_possible(i, mixed) for i in range(120)) for mixed in (False, True)}


def _validate(run, mode, *, mixed=False):
    check_fields(run, _HEADER, ('mode', 'samples'), mixed=mixed)
    if (mode not in ORDER or run['mode'] != mode or run['software'] or not run['luid'] or not run['vendor'] or
            (run['width'], run['height'], run['period']) != (960, 540, 60) or
            (run['warmup'], run['frames']) != (120, 1200)):
        raise ValueError('Wrong plain damage measurement header')
    rows = run['samples']
    if not isinstance(rows, list) or len(rows) != 1320:
        raise ValueError('Missing or extra plain frames')
    reduced = False
    for i, row in enumerate(rows):
        check_fields(row, _FRAME)
        if (row['i'] != i or not row['wall_ns'] or bool(row['interval_ns']) != bool(i)
                or (i and row['wall_ns'] > row['interval_ns'])):
            raise ValueError(f'Invalid plain return timing at {i}')
        # 48 clipped cards plus the moving badge and full-window overlay.
        # The union of the two shadow bounds spans two rows and 2..4
        # columns. Each surviving card contributes exactly three draws.
        draws = row['draws']
        if draws not in _POSSIBLE[mixed][i if i < 60 else 60 + i % 60]:
            raise ValueError(f'Invalid submitted draw count at {i}')
        if draws < 147:
            if not i or mode == 'plain-full':
                raise ValueError(f'Unexpected partial submission at {i}')
            reduced |= i >= run['warmup']
    if mode == 'plain-partial' and not reduced:
        raise ValueError('No reduced submission after warmup')


def parse(text, mode, *, mixed=False):
    lines = records(text)
    run = read_record(next(lines, ''), 'damage.plain')
    check_fields(run, _HEADER, ('mode',), mixed=mixed)
    run['samples'] = [read_record(next(lines, ''), 'damage.return') for _ in range(1320)]
    if next(lines, '') != 'damage.end frames=1320' or next(lines, None) is not None:
        raise ValueError('Incomplete or mixed plain timing log')
    _validate(run, mode, mixed=mixed)
    return run


def _process(run):
    rows = run['samples'][run['warmup']:]
    metrics = timing_metrics(rows, ('wall', 'interval'), mixed='mixed' in run)
    metrics['draws'] = sum(row['draws'] for row in rows)
    metrics['reduced_frames'] = sum(row['draws'] < 147 for row in rows)
    metrics['full_frames'] = len(rows) - metrics['reduced_frames']
    return dict(mode=run['mode'], metrics=metrics)


def summarize(verification, runs):
    return summarize_pairs(verification, runs, ORDER, _HEADER, _validate, _process)
