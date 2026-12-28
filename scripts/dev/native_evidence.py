"""Ordered S6 inline callback, device-affinity and GPU retirement evidence."""
import re

from offscreen_evidence import verify_records


def verify(log: str, backend: str, *, surface=None, allow_software=False) -> None:
    if re.search(r'\bnative mismatch\b', log, re.I):
        raise ValueError('Mismatched S6 native pixels')

    def sample(scale, pixels):
        return rf'native\.reference scale={scale} pixels={pixels} max_linear_byte_error=[01]'

    def allocations(count):
        return rf'native\.allocations output={count} expected={count}'

    def retired(stage, count):
        return rf'native\.retirement stage={stage} retired/created output={count}/{count} ok=1'

    expected = [
        sample(1, 8192), allocations(4),
        r'native\.rejected reason=targets', r'native\.rejected reason=pixels', allocations(4),
        sample(1, 8192), r'native\.uncaptured frames=12 callbacks=48',
        sample(1, 8192), allocations(4), retired('empty', 4),
        sample(2, 32768), allocations(8), r'native\.rejected reason=foreign-device',
        r'native\.orphan expired=1 callbacks=0',
        retired('closed', 8), r'native\.rejected reason=expired',
        sample(1, 4096),
    ]
    if backend == 'metal':
        expected.append(r'native\.registry first=([1-9][0-9]{0,19}) second=\1')
    expected.append(retired('reopened', 9))
    if backend == 'metal':
        # The first device records 16 x 4, the second 2 x 1. Of these,
        # 12 x 4 and the final 1 x 1 require completion without readback.
        expected.append(r'native\.completion frames=18 callbacks=66 uncaptured_frames=13 '
                        r'uncaptured_callbacks=49 failed=0 pending=0 ok=1')
    expected.append('S6 native: callbacks, UI composition, budgets, device affinity and retirement passed')
    verify_records(log, 'S6', ('native',), expected, backend, allow_software=allow_software, surface=surface)
