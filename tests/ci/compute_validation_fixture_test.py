"""Synthetic S4 logs only. These tests neither launch nor certify a renderer."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
from check_compute_probe import check
from compute_evidence import verify

LAYER = 'Inserted device layer "VK_LAYER_KHRONOS_validation"\n'
SAMPLE = 'compute.reference scale=1 bins=68 pixels=9792 max_linear_byte_error=1\n'
STABLE = 'compute.allocations input=4 sums=4 output=4 expected=4\n'
COMPLETION = ('compute.completion frames=23 dispatches=89 uncaptured_frames=12 '
              'uncaptured_dispatches=48 failed=0 pending=0 ok=1\n')


def evidence(backend='vulkan', surface='x11', *, wrong=False, software=False):
    name = {'dx12': 'DX12', 'vulkan': 'Vulkan', 'metal': 'Metal'}[backend]
    events = (f'surface={surface} requested={backend} actual={backend} adapter=Test GPU 1 '
              f'generation=1 software={int(software)} fallback=\n')
    events += (SAMPLE * 2 + STABLE) * 3
    events += 'compute.uncaptured frames=12 dispatches=48 input_bytes=0\n' + STABLE
    events += SAMPLE + f'compute.rejected {name} compute target budget exceeded\n' * 3 + SAMPLE + STABLE
    if wrong:
        events += f'compute.rejected Missing {name} compute target\n' + SAMPLE
        events += 'compute.target recovered=1 dispatches=68 input_bytes=0\n' + STABLE
    events += (
        'compute.reference scale=1 bins=17 pixels=9792 max_linear_byte_error=1\n'
        'compute.boundary inputs=1048576 groups=16384\n'
        'compute.allocations input=5 sums=5 output=5 expected=5\n'
        'compute.retirement stage=empty retired/created input=5/5 sums=5/5 output=5/5 ok=1\n'
        'compute.reference scale=2 bins=68 pixels=39168 max_linear_byte_error=1\n'
        'compute.allocations input=9 sums=9 output=9 expected=9\n'
        'compute.input uploads=17 bytes=4213472\n'
        'compute.retirement stage=closed retired/created input=9/9 sums=9/9 output=9/9 ok=1\n')
    if backend == 'metal':
        events += COMPLETION
    return events + 'S4 compute: histogram, weighted sums, bars, budgets and retirement passed\n'


class ComputeValidation(unittest.TestCase):
    def test_reject_incomplete_evidence(self):
        log = LAYER + evidence()
        check(log, 'x11')
        check(log.replace('error=1', 'error=0'))
        for old, new in ((LAYER, ''), (SAMPLE, ''), ('error=1', 'error=2'), ('bins=17', 'bins=16'),
                         ('pixels=9792', 'pixels=97920'), ('pixels=39168', 'pixels=39167'),
                         ('sums=9/9', 'sums=8/9'), ('input=5/5', 'input=4/5'), ('output=9/9', 'output=8/8'),
                         ('ok=1', 'ok=0'), ('groups=16384', 'groups=16383'), ('inputs=1048576', 'inputs=0'),
                         ('budget', 'budget?'), ('x11', 'wayland'), ('dispatches=48', 'dispatches=47'),
                         ('uploads=17', 'uploads=18'), ('input_bytes=0', 'input_bytes=4'),
                         ('bytes=4213472', 'bytes=4213476'), ('expected=9', 'expected=8')):
            with self.subTest(old=old), self.assertRaises(ValueError):
                check(log.replace(old, new, 1), 'x11')

    def test_ordered_evidence_and_recovery(self):
        for backend, surface in (('metal', 'cocoa'), ('dx12', 'win32'), ('vulkan', 'wayland')):
            log = evidence(backend, surface, wrong=True)

            def check_target(text):
                verify(text, backend, surface=surface, wrong_target=True)

            check_target(log)
            lines = log.splitlines(keepends=True)
            for i, line in enumerate(lines):
                for n in (0, 2):
                    with self.subTest(backend=backend, index=i, copies=n), self.assertRaises(ValueError):
                        check_target(''.join(lines[:i] + [line] * n + lines[i + 1:]))
                if i and lines[i - 1] != line:
                    with self.subTest(backend=backend, swapped=i), self.assertRaises(ValueError):
                        check_target(''.join(lines[:i - 1] + [line, lines[i - 1]] + lines[i + 1:]))
            for bad in (log + log, log + 'compute.stale\n', log.replace('Missing', 'Unexpected'),
                        log.replace('recovered=1', 'recovered=0'), log.replace('dispatches=68', 'dispatches=64'),
                        log.replace('dispatches=68 input_bytes=0', 'dispatches=68 input_bytes=4'),
                        evidence(backend, surface)):
                with self.assertRaises(ValueError):
                    check_target(bad)
            with self.assertRaises(ValueError):
                verify(log, backend)

    def test_metal_completion_required(self):
        log = evidence('metal', 'cocoa', wrong=True)
        verify(log, 'metal', wrong_target=True)
        for old, new in ((COMPLETION, ''), (COMPLETION, COMPLETION * 2),
                         ('frames=23', 'frames=22'), ('dispatches=89', 'dispatches=88'),
                         ('uncaptured_frames=12', 'uncaptured_frames=11'),
                         ('uncaptured_dispatches=48', 'uncaptured_dispatches=44'),
                         ('failed=0', 'failed=1'), ('pending=0', 'pending=1'), ('ok=1', 'ok=0')):
            with self.subTest(old=old), self.assertRaises(ValueError):
                verify(log.replace(COMPLETION, COMPLETION.replace(old, new)), 'metal', wrong_target=True)
        for backend in ('dx12', 'vulkan'):
            other = evidence(backend, 'win32', wrong=True)
            with self.assertRaises(ValueError):
                verify(other.replace('S4 compute:', COMPLETION + 'S4 compute:'), backend, wrong_target=True)

    def test_native_identity(self):
        for system in ('win32', 'wayland', 'x11'):
            log = LAYER + evidence(surface=system, software=True)
            check(log, system, allow_software=True)
            with self.assertRaises(ValueError):
                check(log, system)
        hardware = evidence('metal', 'cocoa', wrong=True)
        for old, new in (('cocoa', 'win32'), ('requested=metal', 'requested=vulkan'), ('actual=metal', 'actual=2'),
                         ('adapter=Test GPU 1', 'adapter='), ('software=0', 'software=1'),
                         ('generation=1', 'generation=0'), ('generation=1', 'generation=2'),
                         ('fallback=', 'fallback=software')):
            with self.subTest(old=old), self.assertRaises(ValueError):
                verify(hardware.replace(old, new), 'metal', wrong_target=True)
        with self.assertRaises(ValueError):
            verify(hardware, 'metal', allow_software=True, wrong_target=True)
        with self.assertRaises(ValueError):
            verify(evidence('metal', 'cocoa'), 'metal')

    def test_diagnostics_win_over_success(self):
        for message in ('SYNC-HAZARD', 'VUID-VkDispatch', 'Validation Error', 'Validation Warning'):
            with self.assertRaisesRegex(ValueError, 'diagnostics'):
                check(LAYER + evidence() + message)
        for backend, surface, message in (('dx12', 'win32', 'D3D12 ERROR: device lost'),
                                          ('metal', 'cocoa', 'MTLCommandBufferErrorTimeout'),
                                          ('metal', 'cocoa', 'Metal API Validation Error'),
                                          ('metal', 'cocoa', 'compute mismatch x=0')):
            with self.assertRaisesRegex(ValueError, 'diagnostics'):
                verify(evidence(backend, surface, wrong=True) + message, backend, wrong_target=True)


if __name__ == '__main__':
    unittest.main()
