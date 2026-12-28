"""Synthetic ordered S5 logs, including distinct dependency rejection runs."""
import unittest

from graph_probe_fixture_test import COMPLETION, DONE, evidence
from graph_evidence import verify

DEVICES = [('metal', 'cocoa'), ('dx12', 'win32'), ('vulkan', 'x11'), ('vulkan', 'wayland')]


class GraphEvidence(unittest.TestCase):
    def test_ordered_records(self):
        for backend, surface in DEVICES:
            for reject in (None, 'S3', 'S4', 'S5'):
                def check(log):
                    verify(log, backend, surface=surface, reject_target=reject)

                log = evidence(backend, surface, reject)
                check(log)
                lines = log.splitlines(keepends=True)
                for i, line in enumerate(lines):
                    for copies in (0, 2):
                        with self.subTest(backend=backend, reject=reject, index=i, copies=copies), \
                                self.assertRaises(ValueError):
                            check(''.join(lines[:i] + [line] * copies + lines[i + 1:]))
                    if i and lines[i - 1] != line:
                        with self.subTest(backend=backend, reject=reject, swapped=i), self.assertRaises(ValueError):
                            check(''.join(lines[:i - 1] + [line, lines[i - 1]] + lines[i + 1:]))
                for tail in (log, 'graph.unknown stale=1\n', 'other.retirement stage=empty\n', 'compute.stale\n'):
                    with self.assertRaises(ValueError):
                        check(log + tail)

    def test_hidden_dependencies_are_not_interchangeable(self):
        for backend, surface in DEVICES:
            for reject in ('S3', 'S4', 'S5'):
                log = evidence(backend, surface, reject)
                for different in (None, 'S3', 'S4', 'S5'):
                    if different != reject:
                        with self.assertRaises(ValueError):
                            verify(log, backend, reject_target=different)
                for bad in (log + DONE, log.replace('submitted=0', 'submitted=1'),
                            log.replace('bitmap=retained', 'bitmap=missing'), log.replace('Missing', 'Bad'),
                            log.replace('input=0', 'input=1'), log.replace('color=0', 'color=1'),
                            log.replace('scratch=0', 'scratch=1'), log.replace('dispatches=0', 'dispatches=1'),
                            evidence(backend, surface)):
                    if bad != log:
                        with self.assertRaises(ValueError):
                            verify(bad, backend, reject_target=reject)

    def test_metal_hardware_and_completions(self):
        log = evidence('metal', 'cocoa')
        for old, new in (('cocoa', 'win32'), ('actual=metal', 'actual=dx12'), ('software=0', 'software=1'),
                         ('adapter=Test GPU', 'adapter='), ('generation=1', 'generation=0'), (COMPLETION, ''),
                         ('frames=20', 'frames=19'), ('dispatches=20', 'dispatches=21'),
                         ('uncaptured_frames=12', 'uncaptured_frames=13'),
                         ('uncaptured_dispatches=12', 'uncaptured_dispatches=11'),
                         ('failed=0', 'failed=1'), ('pending=0', 'pending=1')):
            with self.subTest(old=old), self.assertRaises(ValueError):
                verify(log.replace(old, new), 'metal')
        with self.assertRaises(ValueError):
            verify(log, 'metal', allow_software=True)
        for backend, surface in DEVICES[1:]:
            with self.assertRaises(ValueError):
                verify(evidence(backend, surface).replace(DONE, COMPLETION + DONE), backend)

    def test_diagnostics_override_success(self):
        for backend, surface, message in (('metal', 'cocoa', 'Metal API Validation Error'),
                                          ('metal', 'cocoa', 'MTLCommandBufferErrorTimeout'),
                                          ('metal', 'cocoa', 'graph mismatch x=4'),
                                          ('dx12', 'win32', 'D3D12 ERROR: invalid'),
                                          ('dx12', 'win32', 'graph.target mismatch x=1')):
            with self.assertRaisesRegex(ValueError, 'diagnostics'):
                verify(evidence(backend, surface) + message, backend)


if __name__ == '__main__':
    unittest.main()
