"""Validate one complete S3 frame sequence. Checking exit status belongs to the runner."""
from offscreen_backends import NAMES
from offscreen_evidence import verify_events


def verify(log: str, backend: str, *, allow_software=False, surface=None, wrong_target=False) -> None:
    def sample(scale, pixels):
        return rf'mesh\.reference scale={scale} pixels={pixels} max_linear_byte_error=[0-4]'

    def drained(stage, count):
        pair = f'{count}/{count}'
        return rf'mesh\.retirement stage={stage} retired/created color={pair} depth={pair} ok=1'

    reference = sample(1, 9520)
    stable = r'mesh\.allocations color=4 depth=4 expected=4'
    budget = rf'mesh\.rejected {NAMES.get(backend)} mesh target budget exceeded'
    recovery = (rf'mesh\.rejected Missing {NAMES.get(backend)} mesh target',
                reference, r'mesh\.target recovered=1 renders=4 reuses=64', stable)
    expected = (
        *((reference, reference, stable) * 3),
        r'mesh\.uncaptured frames=12 reuses=48', stable,
        reference, budget, budget, reference,
        *(recovery if wrong_target else ()),
        drained('empty', 4), sample(2, 38080), drained('closed', 8),
        'S3 mesh: vertex and fragment programs, depth, ranges, blend, UI clip and reuse passed',
    )
    verify_events(log, 'S3', 'mesh', expected, backend, allow_software=allow_software,
                  surface=surface, wrong_target=wrong_target)
