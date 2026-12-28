"""Validate the ordered S4 allocations, dispatches, upload reuse and reference pixels."""
from offscreen_backends import NAMES
from offscreen_evidence import verify_events


def verify(log: str, backend: str, *, allow_software=False, surface=None, wrong_target=False) -> None:
    def sample(scale, bins, pixels):
        return rf'compute\.reference scale={scale} bins={bins} pixels={pixels} max_linear_byte_error=[01]'

    def stable(count):
        return rf'compute\.allocations input={count} sums={count} output={count} expected={count}'

    def drained(stage, count):
        pair = f'{count}/{count}'
        return rf'compute\.retirement stage={stage} retired/created input={pair} sums={pair} output={pair} ok=1'

    name = NAMES.get(backend)
    reference = sample(1, 68, 9792)
    budget = rf'compute\.rejected {name} compute target budget exceeded'
    recovery = (rf'compute\.rejected Missing {name} compute target', reference,
                r'compute\.target recovered=1 dispatches=68 input_bytes=0', stable(4))
    completion = (r'compute\.completion frames=23 dispatches=89 uncaptured_frames=12 '
                  r'uncaptured_dispatches=48 failed=0 pending=0 ok=1')
    expected = (
        *((reference, reference, stable(4)) * 3),
        r'compute\.uncaptured frames=12 dispatches=48 input_bytes=0', stable(4),
        reference, budget, budget, budget, reference, stable(4),
        *(recovery if wrong_target else ()),
        sample(1, 17, 9792), r'compute\.boundary inputs=1048576 groups=16384', stable(5),
        drained('empty', 5), sample(2, 68, 39168), stable(9),
        r'compute\.input uploads=17 bytes=4213472', drained('closed', 9),
        *((completion,) if backend == 'metal' else ()),
        'S4 compute: histogram, weighted sums, bars, budgets and retirement passed',
    )
    verify_events(log, 'S4', 'compute', expected, backend, allow_software=allow_software,
                  surface=surface, wrong_target=wrong_target)
