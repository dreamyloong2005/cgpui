"""Fixed Windows probe requests with their exact pre-window rejection contracts."""
from contextlib import contextmanager
from itertools import product
from pathlib import Path
from tempfile import TemporaryDirectory

BUSY = b'desktop test busy: benchmark not started'


def _invalid(name):
    if name == 'lab_progress_optical.exe':
        usage = b'Usage: lab_progress_optical CLOCK_ID ([A-Za-z0-9_-]{1,64})'
        return [(args, 2, usage) for args in ((), ('',), ('two words',), ('bad?',), ('a' * 65,), ('a', 'b'))]
    if name == 'lab_vulkan_damage.exe':
        usage = b'usage: lab_vulkan_damage verify|full|partial|plain-full|plain-partial [mixed]'
        return [(args, 2, usage) for args in ((), ('mixed',), ('verify', 'invalid'), ('partial', 'mixed', 'mixed'))]
    if name == 'lab_static_theme.exe':
        usage = b'lab_static_theme BACKEND stable|alternate plain|observed [reserve]'
        # Wrong arity prints usage, invalid values at the right arity are silent.
        return [((), 2, usage), (('dx12', 'stable'), 2, usage), (('vulkan', 'stable', 'plain', 'mixed'), 2, usage),
                (('metal', 'stable', 'plain'), 2, b''), (('dx12', 'unknown', 'plain'), 2, b''),
                (('vulkan', 'stable', 'unknown'), 2, b'')]
    raise ValueError('No invalid-argument cases for this probe')


@contextmanager
def cases(name, *, reserve, mixed, invalid_args):
    if invalid_args:
        if reserve or mixed:
            raise ValueError('Invalid-argument checks are separate from workload modes')
        yield _invalid(name)
        return
    if name == 'lab_static_theme.exe' and not mixed:
        base = list(product(('dx12', 'vulkan'), ('stable', 'alternate'), ('plain', 'observed')))
        modes = base + ([(*args, 'reserve') for args in base] if reserve else [])
    elif name == 'lab_vulkan_damage.exe' and not reserve:
        base = [(m,) for m in ('verify', 'full', 'partial', 'plain-full', 'plain-partial')]
        modes = base + ([(*args, 'mixed') for args in base] if mixed else [])
    elif name == 'lab_dock_placement.exe' and not (reserve or mixed):
        modes = product(('dx12', 'vulkan'), ('win32',), ('normal', 'minimized', 'maximized', 'fullscreen'))
        yield [(args, 3, BUSY) for args in modes]
        return
    elif name == 'lab_progress_optical.exe' and not (reserve or mixed):
        modes = [('lease-check',)]
    elif name == 'lab_shader_probe.exe' and not (reserve or mixed):
        with TemporaryDirectory(prefix='h2-busy-') as tmp:
            path = str(Path(tmp).resolve() / 'progress.cglive')
            yield [((b, '--watch-effect', path, *opt), 6, BUSY) for b in ('dx12', 'vulkan')
                   for opt in ((), ('--measure',), ('--reject-target',))]
        return
    else:
        raise ValueError('Unknown Windows probe or incompatible workload flag')
    yield [(args, 6, BUSY) for args in modes]
