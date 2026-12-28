"""S3 synthetic sequences: cross-backend policy, validation and ordered rejects."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
from check_mesh_probe import check
from mesh_evidence import verify

LAYER = 'Inserted device layer "VK_LAYER_KHRONOS_validation"\n'
SAMPLE = 'mesh.reference scale=1 pixels=9520 max_linear_byte_error=1\n'
STABLE = 'mesh.allocations color=4 depth=4 expected=4\n'


def evidence(backend='vulkan', surface='win32', *, wrong=False):
    name = {'dx12': 'DX12', 'vulkan': 'Vulkan'}[backend]
    result = (f'surface={surface} requested={backend} actual={backend} adapter=Intel(R) Graphics '
              'generation=1 software=0 fallback=\n')
    result += (SAMPLE * 2 + STABLE) * 3
    result += 'mesh.uncaptured frames=12 reuses=48\n' + STABLE
    result += SAMPLE + f'mesh.rejected {name} mesh target budget exceeded\n' * 2 + SAMPLE
    if wrong:
        result += f'mesh.rejected Missing {name} mesh target\n' + SAMPLE
        result += 'mesh.target recovered=1 renders=4 reuses=64\n' + STABLE
    return result + (
        'mesh.retirement stage=empty retired/created color=4/4 depth=4/4 ok=1\n'
        'mesh.reference scale=2 pixels=38080 max_linear_byte_error=1\n'
        'mesh.retirement stage=closed retired/created color=8/8 depth=8/8 ok=1\n'
        'S3 mesh: vertex and fragment programs, depth, ranges, blend, UI clip and reuse passed')


class MeshValidation(unittest.TestCase):
    def test_fail_closed(self):
        log = LAYER + evidence()
        check(log)
        for bad in (log + 'SYNC-HAZARD', log + 'Validation Warning', log.replace(LAYER, ''),
                    log.replace(SAMPLE, '', 1), log.replace('error=1', 'error=5', 1),
                    log.replace('depth=8/8', 'depth=7/8'), log.replace('budget', 'budget?', 1),
                    log.replace(STABLE, '', 1), log.replace(STABLE, STABLE * 2, 1), log + '\n' + log,
                    log.replace('requested=vulkan', 'requested=dx12'), log.replace('fallback=', 'fallback=vk')):
            with self.assertRaises(ValueError):
                check(bad)

    def test_rejection_is_never_optional_in_a_wrong_target_run(self):
        for backend in ('dx12', 'vulkan'):
            for wrong in (True, False):
                log = evidence(backend, wrong=wrong)
                verify(log, backend, wrong_target=wrong)
                with self.assertRaises(ValueError):
                    verify(log, backend, wrong_target=not wrong)
                lines = log.splitlines(keepends=True)
                for i, line in enumerate(lines):
                    for n in (0, 2):
                        with self.subTest(backend=backend, index=i, copies=n), self.assertRaises(ValueError):
                            verify(''.join(lines[:i] + [line] * n + lines[i + 1:]), backend, wrong_target=wrong)

    def test_software_requires_permission_and_matching_surface(self):
        for system in ('win32', 'x11', 'wayland'):
            log = LAYER + evidence(surface=system, wrong=True).replace('software=0', 'software=1')
            check(log, surface=system, allow_software=True, wrong_target=True)
            with self.assertRaises(ValueError):
                check(log, surface=system, wrong_target=True)
            with self.assertRaises(ValueError):
                check(log, surface='cocoa', allow_software=True, wrong_target=True)
            with self.assertRaises(ValueError):
                check(log.replace(LAYER, ''), surface=system, allow_software=True, wrong_target=True)

    def test_diagnostics_override_a_complete_record(self):
        for diagnostic in ('D3D12 ERROR: device lost', 'DXGI WARNING: invalid', 'mesh mismatch x=1'):
            with self.assertRaisesRegex(ValueError, 'diagnostics'):
                verify(diagnostic + '\n' + evidence('dx12'), 'dx12')


if __name__ == '__main__':
    unittest.main()
