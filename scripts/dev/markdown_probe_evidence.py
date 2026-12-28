"""Validate the C5 edit and file replay transcripts, without launching a window."""
import math
import re


# These are independent checkpoints, not just a terminal "done" line.
EDIT = {
    'inline_edit': 'direction=backward combined=ok shared_closer=ok face_masks=4 strike=verified readback=7 '
                   'undo=8 redo=1 frames=18',
    'inline_lines': 'direction=backward strike=ok toggle=ok undo=3 redo=1 frames=8',
    'visible_edit': 'shift_reverse=ok placement=ok bold=ok link=ok image=ok backspace=2 delete=3 undo=6 redo=1 frames=27',
    'visible_break': 'bold=ok task_link=ok reverse=ok preedit=ok commit=ok placement=ok undo=7 redo=3 frames=23',
    'visible_lines': 'direction=backward tasks=ok link=ok italic=ok placement=ok undo=4 redo=2 frames=13',
    'visible_merge': 'direction=backward tasks=ok link=ok italic=ok placement=ok text=1 backspace=1 delete=1 '
                     'undo=5 redo=2 frames=14',
    'table.format': 'direction=backward cells=6 rule=skipped strike=ok toggle=ok bold=ok italic=ok '
                    'undo=5 redo=1 readback=7 frames=15',
}
PRESENT = 'input=injected physical_input=0 present=verified '
FACE = 'inline.face'
PIXELS = 'table.format.pixels'
ORDER = ['dual', *([FACE] * 4), 'inline_edit', 'inline_lines', 'visible_edit', 'visible_break', 'visible_lines',
         'visible_merge', *([PIXELS] * 3), 'table.format', 'latency', 'reflow']


def number(value):
    n = float(value)
    if not math.isfinite(n) or n < 0:
        raise ValueError(f'Expected a finite non-negative number: {value}')
    return n


def device(log, renderer=None):
    headers = [line for line in log.splitlines() if ' software=' in line]
    pattern = r'(\S.*?) software=([01]) scale=(\S+) '
    pattern += 'backend=' + renderer if renderer else r'viewport=[1-9]\d*x[1-9]\d* nodes=[1-9]\d* first_renderer_ms=(\S+)'
    found = re.fullmatch(pattern, headers[0]) if len(headers) == 1 else None
    if not found or not number(found[3]):
        raise ValueError('Missing, duplicated or invalid Markdown device line')
    if not renderer:
        number(found[4])
    return dict(adapter=found[1], software=found[2] == '1', scale=number(found[3]))


def records(log, order):
    events = []
    for line in log.splitlines():
        tag, _, rest = line.partition(' ')
        if not tag.startswith('markdown.'):
            continue
        for field in rest.split():
            if field.startswith(('physical_input=', 'physical=')) and field not in ('physical_input=0', 'physical=unverified'):
                raise ValueError('Injected events cannot establish physical input')
        name = tag.removeprefix('markdown.')
        if name in (*ORDER, 'roundtrip'):
            events.append((name, rest))
    if [name for name, _ in events] != order:
        raise ValueError(f'Missing, duplicated or out-of-order Markdown events: {[n for n, _ in events]}')
    return events


def fields(name, row, fixed, variable=()):
    values = {}
    for token in row.split():
        key, _, value = token.partition('=')
        if not key or not value or key in values:
            raise ValueError(f'{name}: invalid field {token}')
        values[key] = value
    expected = dict(token.split('=') for token in fixed.split())
    if values.keys() != expected.keys() | set(variable) or not expected.items() <= values.items():
        raise ValueError(f'{name}: unexpected replay result: {row}')
    return values


def face(row, step):
    names = ('bold', 'bold_italic', 'italic', 'regular')
    values = fields(FACE, row, f'step={step} clear=1', (*names, 'simulation_mask'))
    scores = [number(values[k]) for k in names]
    best = scores.pop(step)
    # The native scores are printed with six significant digits.
    if not 0 <= int(values['simulation_mask']) <= 15 or not .90 <= best <= 1 or best - max(scores) < .014998:
        raise ValueError(f'Wrong font face at step {step}')


def table(row, step):
    match = re.fullmatch(rf'step={step} changed=((?: \d+){{6}}) rule=0 third_column=0', row)
    if not match or min(map(int, match[1].split())) < 8:
        raise ValueError(f'Invalid strike readback at step {step}')
    return tuple(map(int, match[1].split()))


def latency(row):
    samples = [f'{op}_{stat}_ms' for op in ('insert', 'undo') for stat in ('p50', 'p95', 'max')]
    values = fields('latency', row, PRESENT + 'clock=cpu_wall endpoint=after_frame rounds=30 max_projected=1',
                    ['max_reparsed', 'layouts', *samples])
    times = [number(values[k]) for k in samples]
    if (not 1 <= int(values['max_reparsed']) <= 3 or int(values['layouts']) < 60
            or any(x != sorted(x) for x in (times[:3], times[3:]))):
        raise ValueError('Invalid latency distribution or reparse count')


def check(probe, roundtrip, renderer, allow_software=False):
    if renderer not in ('dx12', 'vulkan', 'metal'):
        raise ValueError(f'Unsupported renderer: {renderer}')
    info = device(probe)
    if info != device(roundtrip, renderer) or (info['software'] and not allow_software):
        raise ValueError('Device changed or software adapter was not explicitly allowed')
    faces = iter(range(4))
    steps = iter((1, 3, 5))
    strike = None
    for name, row in records(probe, ORDER):
        if name == 'dual':
            dual = fields(name, row, 'input=injected semantics=ok projections=ok edit=ok undo=ok redo=ok blocks=10000 '
                          'lines=10005 edit_projected=1 history_bytes=10 frames=11', ('visible', 'bottom_first', 'reparsed'))
            if (not 1 <= int(dual['reparsed']) <= 3 or not 1 <= int(dual['visible']) <= 100
                    or not int(dual['lines']) - int(dual['visible']) <= int(dual['bottom_first']) < int(dual['lines'])):
                raise ValueError('Invalid dual-pane viewport or reparse count')
        elif name == FACE:
            face(row, next(faces))
        elif name == PIXELS:
            cells = table(row, next(steps))
            if strike is not None and cells != strike:
                raise ValueError('Restored strike pixels differ from the first application')
            strike = cells
        elif name in EDIT:
            fields(name, row, PRESENT + 'focus=ok projections=ok tail=stable restored=ok ' + EDIT[name])
        elif name == 'latency':
            latency(row)
        elif name == 'reflow':
            stats = fields(name, row, PRESENT + 'added=100000 row_projected=1 row_measured=6 column_frames=8 '
                           'undo=8 redo=2 restored=ok frames=18', ('column_projected', 'layouts'))
            if not 1 <= int(stats['column_projected']) <= 100 or int(stats['layouts']) < 18:
                raise ValueError('Invalid visible column count')
    name, row = records(roundtrip, ['roundtrip'])[0]
    fields(name, row, PRESENT + 'blocks=10000 full_parse=matched projections=ok backward=cjk-emoji-rtl '
           'fence=ok undo=2 redo=1 copy=reopened overwrite=refused frames=11')
    return dict(info, renderer=renderer, physical_input=False)
