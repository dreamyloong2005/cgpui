"""S5 normal graphs and deliberately incomplete target sets are separate native runs."""
from offscreen_backends import NAMES
from offscreen_evidence import verify_records


def allocations(mesh, image, compute):
    return (rf'graph\.mesh\.allocations color={mesh} depth={mesh} expected={mesh}',
            rf'graph\.filter\.allocations source={image} scratch={image} output={image} expected={image}',
            rf'compute\.allocations input={compute} sums={compute} output={compute} expected={compute}')


def drained(stage, mesh, image, compute):
    result = []
    for name, count, roles in [(r'graph\.mesh', mesh, ('color', 'depth')),
                               (r'graph\.filter', image, ('source', 'scratch', 'output')),
                               ('compute', compute, ('input', 'sums', 'output'))]:
        counts = ' '.join(f'{key}={count}/{count}' for key in roles)
        result.append(rf'{name}\.retirement stage={stage} retired/created {counts} ok=1')
    return result


def verify(log: str, backend: str, *, surface=None, allow_software=False, reject_target=None) -> None:
    name = NAMES.get(backend)
    if reject_target is not None:
        if reject_target not in ('S3', 'S4', 'S5'):
            raise ValueError('Select exactly one missing S5 dependency')
        kind = 'compute' if reject_target == 'S4' else 'mesh'
        expected = [rf'graph\.rejected Missing {name} {kind} target',
                    rf'graph\.target rejected={reject_target} submitted=0 bitmap=retained',
                    *allocations(0, 0, 0)]
    else:
        reference = r'graph\.reference scale=1 pixels=9792 max_linear_byte_error=[0-2]'
        expected = [
            reference, rf'graph\.rejected {name} mesh target budget exceeded',
            rf'graph\.rejected {name} compute target budget exceeded',
            reference, reference, reference, allocations(4, 2, 1)[0],
            r'graph\.uncaptured frames=12 dispatches=12 sampled=36 plain_reuses=12',
            reference, reference, reference, *allocations(4, 2, 1), *drained('empty', 4, 2, 1),
            r'graph\.reference scale=2 pixels=39168 max_linear_byte_error=[0-2]',
            *allocations(8, 3, 2), r'graph\.input uploads=4 bytes=2064', *drained('closed', 8, 3, 2),
        ]
    if backend == 'metal':
        total, uncaptured = (0, 0) if reject_target else (20, 12)
        expected.append(rf'graph\.completion frames={total} dispatches={total} uncaptured_frames={uncaptured} '
                        rf'uncaptured_dispatches={uncaptured} failed=0 pending=0 ok=1')
    if not reject_target:
        expected.append('S5 graph: compute, filter, mesh dependencies, budgets and retirement passed')
    verify_records(log, 'S5', ('graph', 'compute'), expected, backend,
                   allow_software=allow_software, surface=surface)
