"""Validate native Progress checkpoints, not just the application's exit status."""
import re

from progress_timings import audit_timings

DEVICE = r'system=(?P<system>win32|x11|wayland|cocoa) software=(?P<software>[01]) (?P<adapter>\S.*)'
OBSERVE = re.compile(r'(?P<backend>dx12|vulkan|metal) seq=([12]) nodes=3 slider=(25|75)% ' + DEVICE)
CAPTURE = re.compile(r'window=([1-9]\d*) seq=([1-9]\d*) dpi=(\d+(?:\.\d+)?) size=([1-9]\d*)x([1-9]\d*) '
                     r'slider=(25|75)% pixel\(60,10\)=(blue|green) backend=(?P<backend>dx12|vulkan|metal) ' + DEVICE)
EFFECT = re.compile(r'(?P<adapter>\S.*) software=(?P<software>[01]) dpi=(\d+(?:\.\d+)?) '
                    r'frame=([1-9]\d*) slider=(25|75)% effects=4 pixels=ok system=(?P<system>win32|x11|wayland|cocoa) '
                    r'backend=(?P<backend>dx12|vulkan|metal)')
LIVE = re.compile(r'adapter=(?P<adapter>\S.*) software=(?P<software>[01]) system=(?P<system>win32|x11|wayland|cocoa) '
                  r'backend=(?P<backend>dx12|vulkan|metal) effects=(?P<effect>[01])')
PHASE = re.compile(r'phase=(\d+) revision=([1-9]\d*) two windows=ok focus=ok slider=75% pixels=ok '
                   r'error=([01]) width=(128|200)')
REJECT = re.compile(r'"[^"\r\n]*[\\/]progress\.live\.json":2:37: expected #RRGGBB \(rejected r(\d+), keeping r(\d+)\)')


def parse(pattern, lines, count):
    matches = [pattern.fullmatch(line) for line in lines]
    if len(matches) != count or not all(matches):
        raise ValueError('Incomplete or unexpected native checkpoints')
    return matches


def live(case, lines, stderr):
    header = parse(LIVE, lines[:1], 1)
    if (header[0]['effect'] == '1') != (case == 'combined'):
        raise ValueError('Unexpected effect mode')
    phases = parse(PHASE, lines[1:], 4)
    start = int(phases[0][2])
    actual = [tuple(map(int, row.groups())) for row in phases]
    expected = [(1, start, 0, 128), (2, start, 1, 128), (3, start + 2, 0, 200), (4, start + 3, 0, 200)]
    error, = parse(REJECT, stderr.splitlines(), 1)
    if actual != expected or (int(error[1]), int(error[2])) != (start + 1, start):
        raise ValueError('Missing rejection, recovery or removal')
    return header, dict(line=2, column=37, rejected=int(error[1]), keeping=int(error[2]))


def checkpoints(case, backend, lines, stderr):
    if case in ('live', 'combined'):
        return live(case, lines, stderr)
    if stderr:
        raise ValueError('Unexpected native probe diagnostics')
    if case == 'observation':
        rows = parse(OBSERVE, lines, 2)
        if [row.group(1, 2, 3) for row in rows] != [(backend, '1', '25'), (backend, '2', '75')]:
            raise ValueError('Wrong backend, frame or slider')
    elif case == 'capture':
        rows = parse(CAPTURE, lines, 3)
        a, changed, b = rows
        if (a[1] != changed[1] or a[1] == b[1] or int(changed[2]) <= int(a[2]) or
                a.group(3, 4, 5) != changed.group(3, 4, 5) or
                any(not 0 < float(row[3]) <= 16 for row in rows) or
                [row.group(6, 7) for row in rows] != [('25', 'blue'), ('75', 'green'), ('25', 'blue')]):
            raise ValueError('Stale, mixed or incorrect capture')
    elif case == 'effect':
        rows = parse(EFFECT, lines, 2)
        if (rows[0][3] != rows[1][3] or int(rows[0][4]) >= int(rows[1][4]) or
                [row[5] for row in rows] != ['25', '75'] or
                any(not 0 < float(row[3]) <= 16 for row in rows)):
            raise ValueError('Stale or incorrect effect frame')
    else:
        raise ValueError('Unknown probe')
    return rows, None


def audit(case, system, backend, stdout, stderr, measure=False):
    allowed = {'win32': ('dx12', 'vulkan'), 'x11': ('vulkan',), 'wayland': ('vulkan',), 'cocoa': ('metal',)}
    if backend not in allowed.get(system, ()):
        raise ValueError('Unsupported renderer or window system')
    lines = stdout.splitlines()
    if measure and case != 'live':
        raise ValueError('H1 timings require the plain live probe')
    measurements = lines[5:] if measure else []
    if measure:
        lines = lines[:5]
    rows, rejection = checkpoints(case, backend, lines, stderr)
    timing = audit_timings(measurements, rejection['keeping'] + 3) if measure else None
    adapter, software = rows[0].group('adapter', 'software')
    device = (system, backend, adapter, software)
    if any(row.group('system', 'backend', 'adapter', 'software') != device for row in rows):
        raise ValueError('Unexpected window system, backend or adapter')
    return dict(case=case, system=system, backend=backend, adapter=adapter, software=software == '1', timing=timing,
                physical='unverified', rejection=rejection, input='scene setter' if case == 'observation' else 'TestContext',
                output='frame samples' if case == 'observation' else 'renderer readback', checkpoints=lines)
