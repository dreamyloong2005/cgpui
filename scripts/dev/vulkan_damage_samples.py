"""Read a complete P6 pixel check or timestamp run. Callers also check native exit status."""
import re

if __package__:
    from .vulkan_damage_workload import check_recovery, expected_region, workload_region
else:
    from vulkan_damage_workload import check_recovery, expected_region, workload_region


COMMON = frozenset('luid vendor software width height period'.split())
TIMING = COMMON | set('warmup frames device driver bits tick_ps present_mode'.split())
_VERIFIED = COMMON | {'frames', 'partial'}
_FRAME = frozenset(('i image x y w h reused copies map_bytes draws gpu_ns record_ns prepare_ns '
                    'submit_ns wait_ns acquire_ns present_ns wall_ns interval_ns '
                    'local_bytes nonlocal_bytes private_bytes').split())
_DECIMAL = re.compile(r'0|[1-9][0-9]{0,19}')
_U32 = {'image', 'vendor', 'driver', 'device'}
_CPU = ('record_ns', 'prepare_ns', 'submit_ns', 'wait_ns', 'acquire_ns', 'present_ns')


def read_record(line, tag):
    name, *fields = line.split(' ')
    if name != tag:
        raise ValueError(f'Expected {tag}')
    row = {}
    for token in fields:
        key, _, value = token.partition('=')
        if key in row or not value:
            raise ValueError(f'Duplicate or missing field in {tag}')
        if key == 'mode' and tag in ('damage.begin', 'damage.plain'):
            row[key] = value
        elif _DECIMAL.fullmatch(value):
            row[key] = int(value)
        else:
            raise ValueError(f'Invalid {key} in {tag}')
    return row


def check_fields(row, numbers, extra=(), *, mixed=False):
    if mixed:
        numbers = numbers | {'mixed'}
    if not isinstance(row, dict) or row.keys() != numbers.union(extra):
        raise ValueError('Missing or unexpected damage fields')
    for key in numbers:
        if type(row[key]) is not int or not 0 <= row[key] < (2**32 if key in _U32 else 2**64):
            raise ValueError(f'Invalid unsigned {key}')
    if mixed and row['mixed'] != 1:
        raise ValueError('Expected mixed=1 workload')


def _frames(run, mixed):
    rows = run['samples']
    if not isinstance(rows, list) or len(rows) != 1320:
        raise ValueError('Incomplete or extra damage frames')
    images = {}
    regional = False
    for i, row in enumerate(rows):
        check_fields(row, _FRAME)
        if row['i'] != i or (not mixed and row['copies']) or row['reused'] > 1:
            raise ValueError(f'Invalid frame index, copy or reuse at {i}')
        last = images.get(row['image'])
        region = expected_region(row, last, run['mode'] == 'partial', mixed)
        if (row['x'], row['y'], row['w'], row['h'], row['draws']) != region:
            raise ValueError(f'Wrong render area or draw count for image {row["image"]} at {i}')
        if row['reused'] and (not last or last['w'] != 960 or row['w'] != 960):
            raise ValueError(f'Unexpected command reuse at {i}')
        regional |= i >= run['warmup'] and row['w'] != 960
        if not 0 < sum(row[k] for k in _CPU) <= row['wall_ns']:
            raise ValueError(f'Invalid CPU stages at {i}')
        if bool(i) != bool(row['interval_ns']) or (i and row['wall_ns'] > row['interval_ns']) or not all(
                row[key] for key in ('gpu_ns', 'wall_ns', 'map_bytes', 'draws', 'private_bytes')):
            raise ValueError(f'Missing frame evidence at {i}')
        images[row['image']] = row
    if len(images) > 32:  # One command buffer per image, 32 profiler slots.
        raise ValueError('Exceeded recording capacity')
    if run['mode'] == 'partial' and not regional:
        raise ValueError('No regional pass after warmup')
    if mixed and regional:
        check_recovery(rows[run['warmup']:])


def validate(run, mode, *, mixed=False):
    """Recheck parsed samples before comparison, including data loaded from JSON."""
    if mode not in ('verify', 'full', 'partial'):
        raise ValueError('Unknown damage mode')
    verify = mode == 'verify'
    check_fields(run, _VERIFIED if verify else TIMING, ('mode',) if verify else ('mode', 'samples'), mixed=mixed)
    if (run['mode'] != mode or run['software'] or not run['luid'] or not run['vendor'] or
            (run['width'], run['height'], run['period']) != (960, 540, 60)):
        raise ValueError('Unexpected damage mode, adapter or workload')
    if verify:
        # Three interruptions require >=4 local passes and >=3 seeds among 600 geometry frames.
        low, high = (4, 597) if mixed else (1, 1200)
        if run['frames'] != 1320 or not low <= run['partial'] <= high:
            raise ValueError('Missing full/partial pixel verification')
        return
    if (run['warmup'] != 120 or run['frames'] != 1200 or run['present_mode'] not in (1, 2)
            or not 36 <= run['bits'] <= 64 or not run['tick_ps']):
        raise ValueError('Invalid presentation or timestamp configuration')
    _frames(run, mixed)


def records(text):
    if not isinstance(text, str):
        raise ValueError('Expected native damage log')
    # VulkanRendererState's deleter cannot propagate a failed idle wait.
    # The driver captures stderr together with the structured output.
    if 'CGPUI: Vulkan shutdown wait failed' in text:
        raise ValueError('Vulkan retirement failed')
    return (line for line in text.replace('\r\n', '\n').split('\n') if line.lstrip().startswith('damage.'))


def parse(text, mode, *, mixed=False):
    lines = records(text)
    if mode == 'verify':
        run = read_record(next(lines, ''), 'damage.verified')
        if 'mode' in run:
            raise ValueError('Unexpected mode in verification')
        run['mode'] = mode
    else:
        run = read_record(next(lines, ''), 'damage.begin')
        if 'samples' in run:
            raise ValueError('Unexpected samples in header')
        run['samples'] = [read_record(next(lines, ''), 'damage.frame') for _ in range(1320)]
        if next(lines, '') != 'damage.end frames=1320':
            raise ValueError('Missing damage completion marker')
    if next(lines, None) is not None:
        raise ValueError('Extra damage records')
    validate(run, mode, mixed=mixed)
    return run
