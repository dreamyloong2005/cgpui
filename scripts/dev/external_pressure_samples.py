"""Validate the complete S6 native pressure stdout; callers also check exit status."""
import re

if __package__:
    from . import scene_watermarks as watermarks
    from .external_image_events import sample
else:
    import scene_watermarks as watermarks
    from external_image_events import sample


_SURFACES = (('dx12', 'win32'), ('vulkan', 'win32'), ('vulkan', 'x11'), ('vulkan', 'wayland'))
_PHASES = ('producer_ns', 'ready_ns', 'host_ns', 'ui_ns', 'submit_ns', 'present_ns')


def _expect(lines, expected):
    if next(lines, None) != expected:
        raise ValueError(f'Expected {expected}')


def _reference(lines, frame):
    for pattern in (sample(0), sample(0), sample(frame, scale=2), sample(0, visible=0)):
        if not re.fullmatch(pattern, next(lines, '')):
            raise ValueError(f'Invalid pixel control for frame {frame}')


def _memory(lines, platform, adapter, cycle, stage='drained'):
    suffix = f' stage={stage} cycle={cycle}'
    row = watermarks.fields(next(lines, ''), 'scene3d.process' + suffix)
    metrics = {key: watermarks.number(row, key) for key in watermarks.PROCESS[platform]}
    if row != {'platform': platform}:
        raise ValueError(f'Unexpected process sample at{suffix}')
    if platform == 'windows':
        dxgi = watermarks.fields(next(lines, ''), 'scene3d.dxgi' + suffix)
        metrics.update(watermarks.dxgi(dxgi, adapter))
        metrics['luid'] = adapter['luid']
    return dict(stage=stage, cycle=cycle, platform=platform, **metrics)


def _cycle(line, cycle, blocked):
    number = 1 + (cycle - 1) % 255
    counts = dict(cycle=cycle, number=number, created=cycle, retired=cycle, recorded=cycle,
                  polls=cycle * 3, errors=0, blocked=blocked, live=1)
    prefix = 'pressure.cycle' + ''.join(f' {key}={value}' for key, value in counts.items())
    row = watermarks.fields(line, prefix)
    if tuple(row) != _PHASES:
        raise ValueError(f'Unexpected phases in cycle {cycle}')
    for key, value in row.items():
        parts = value.split(',')
        single = key in ('producer_ns', 'ready_ns', 'host_ns')
        if len(parts) != (1 if single else 4) or any(
                not re.fullmatch(r'0|[1-9][0-9]{0,19}', part) or int(part) >= 2**64 for part in parts):
            raise ValueError(f'Invalid {key} in cycle {cycle}')
        counts[key] = int(value) if single else list(map(int, parts))
    ui = counts['ui_ns']
    if not min(counts['producer_ns'], counts['ready_ns'], *ui) or (
            counts['host_ns'] < counts['producer_ns'] + counts['ready_ns'] + sum(ui)):
        raise ValueError(f'Invalid host intervals in cycle {cycle}')
    if any(submit + present > frame for submit, present, frame in
           zip(counts['submit_ns'], counts['present_ns'], ui, strict=True)):
        raise ValueError(f'Submit and present exceed frame time in cycle {cycle}')
    return counts


def parse(log: str, backend: str, surface: str, mode: str, allow_software: bool = False) -> dict:
    if (backend, surface) not in _SURFACES or mode not in ('inline', 'queue', 'reuse'):
        raise ValueError('Unsupported pressure backend, surface or mode')
    if mode == 'reuse' and (backend != 'dx12' or allow_software):
        raise ValueError('Queue reuse requires hardware DX12 on Windows')
    if not isinstance(log, str) or not log:
        raise ValueError('Missing pressure output')
    lines = iter(log.replace('\r\n', '\n').removesuffix('\n').split('\n'))
    device = re.fullmatch(
        rf'pressure\.begin surface={surface} backend={backend} mode={mode} software=([01]) '
        r'width=([1-9][0-9]{2,3}) height=([1-9][0-9]{2,3}) generation=1 adapter=([^=\x00-\x1f]+)', next(lines))
    if not device or not device[4].strip():
        raise ValueError('Unexpected pressure workload or missing adapter')
    width, height = int(device[2]), int(device[3])
    # 440x300 is the requested window size, not necessarily its pixel backing.
    if width < 440 or width * 300 != height * 440:
        raise ValueError('Unexpected framebuffer extent')
    software = device[1] == '1'
    if software and not (allow_software is True and backend == 'vulkan' and mode == 'inline'):
        raise ValueError('Software is only available for explicit inline Vulkan controls')
    _reference(lines, 23)
    _expect(lines, 'pressure.warmup frames=120 cycles=30 created=30 retired=30 recorded=30 polls=90 errors=0')
    platform = 'windows' if surface == 'win32' else 'linux'
    adapter = {}
    memory = [_memory(lines, platform, adapter, 0)]
    samples = []
    for cycle in range(1, 301):
        samples.append(_cycle(next(lines, ''), cycle, int(mode != 'inline')))
        if cycle % 25 == 0:
            memory.append(_memory(lines, platform, adapter, cycle))
    _reference(lines, 197)
    _expect(lines, 'pressure.end frames=1200 cycles=300 created=300 retired=300 recorded=300 '
                   'polls=900 errors=0 generation=1')
    memory.append(_memory(lines, platform, adapter, 300, 'closed'))
    if next(lines, None) is not None:
        raise ValueError('Extra records after renderer retirement')
    return dict(backend=backend, mode=mode, adapter=device[4], software=software,
                width=width, height=height, samples=samples, memory=memory)
