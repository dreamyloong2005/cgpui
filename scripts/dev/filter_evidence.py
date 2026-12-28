"""Ordered S2 evidence emitted by a single native filter probe, independent of the runner."""
import re

from offscreen_backends import NAMES, SURFACES


def verify(log, backend, *, allow_software=False, surface=None):
    allowed = SURFACES.get(backend, ())
    if not allowed or (surface is not None and surface not in allowed) or (backend == 'metal' and allow_software):
        raise ValueError('Invalid S2 backend, surface or software policy')
    # Loader diagnostics can be interleaved on stderr. Never splice reports
    # from two probe runs, even if each supplied only part of the sequence.
    lines = iter(line for line in log.splitlines()
                 if line.startswith(('surface=', 'filter.', 'filter rejected:', 'S2 filter:')))

    def expect(pattern, label):
        line = next(lines, '')
        match = re.fullmatch(pattern, line)
        if not match:
            raise ValueError(f'Missing or invalid {label} evidence: {line!r}')
        return match

    def literal(line):
        expect(re.escape(line), line.split()[0])

    device = expect(r'surface=(\w+) requested=(\w+) actual=(\w+) adapter=(.+) '
                    r'generation=([1-9][0-9]*) software=([01]) fallback=', 'surface')
    system, requested, actual, adapter, _, software = device.groups()
    if (system not in allowed or (surface is not None and system != surface) or not adapter.strip()
            or requested != backend or actual != backend or (software == '1' and not allow_software)):
        raise ValueError('S2 surface, device or software policy mismatch')

    def reference(scale, pixels):
        expect(rf'filter\.reference scale={scale} pixels={pixels} max_linear_byte_error=[0-4]', 'filter.reference')

    def staged(phase, count, size):
        literal(f'filter.staged phase={phase} uploads={count} rgba_bytes={size}')

    def drained(phase, count):
        pair = f'{count}/{count}'
        literal(f'filter.retirement stage={phase} retired/created source={pair} scratch={pair} output={pair} ok=1')

    stable = 'filter.allocations source=2 scratch=2 output=2 expected=2'
    for _ in range(3):
        reference(1, 3361)
    edge = expect(r'filter\.backdrop edge_red=([1-9][0-9]{1,2})', 'filter.backdrop')
    if not 15 < int(edge[1]) < 240:
        raise ValueError('Missing blurred backdrop edge')
    literal(stable)
    staged('mixed', 2, 280)
    literal('filter.uncaptured frames=12 submissions=24')
    literal(stable)
    staged('uncaptured', 2, 280)
    expect(r'filter\.replacement pixels=1120 max_linear_byte_error=[0-4]', 'filter.replacement')
    literal(stable)
    staged('replacement', 3, 420)
    for _ in range(2):
        literal(f'filter rejected: {NAMES[backend]} filter target budget exceeded')
    staged('budgets', 7, 436)
    reference(1, 3361)
    drained('empty', 8)
    reference(2, 13441)
    staged('resized', 11, 996)
    drained('closed', 10)
    literal('S2 filter: CPU reference, alpha, edges, nearest/linear, UI clip, scale, IDs, budgets, retirement passed')
    if next(lines, None) is not None:
        raise ValueError('Unexpected trailing S2 evidence')
