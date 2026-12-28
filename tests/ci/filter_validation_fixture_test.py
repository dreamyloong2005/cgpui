"""Pixel success and an exit code of zero alone must never sign off validation."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
from check_filter_probe import check
from filter_evidence import verify

LAYER = 'INFO | LAYER: Inserted device layer "VK_LAYER_KHRONOS_validation"'
REFERENCE = 'filter.reference scale=1 pixels=3361 max_linear_byte_error=2\n'
ALLOCATIONS = 'filter.allocations source=2 scratch=2 output=2 expected=2\n'
REPLACEMENT = 'filter.replacement pixels=1120 max_linear_byte_error=1\n'


def evidence(backend='vulkan', surface='x11'):
    name = {'vulkan': 'Vulkan', 'dx12': 'DX12', 'metal': 'Metal'}[backend]
    rejected = f'filter rejected: {name} filter target budget exceeded\n'
    return (f'surface={surface} requested={backend} actual={backend} adapter=Test GPU 1 '
            'generation=1 software=0 fallback=\n'
            f'{REFERENCE * 3}'
            'filter.backdrop edge_red=111\n'
            f'{ALLOCATIONS}'
            'filter.staged phase=mixed uploads=2 rgba_bytes=280\n'
            'filter.uncaptured frames=12 submissions=24\n'
            f'{ALLOCATIONS}'
            'filter.staged phase=uncaptured uploads=2 rgba_bytes=280\n'
            f'{REPLACEMENT}{ALLOCATIONS}'
            'filter.staged phase=replacement uploads=3 rgba_bytes=420\n'
            f'{rejected * 2}'
            'filter.staged phase=budgets uploads=7 rgba_bytes=436\n'
            f'{REFERENCE}'
            'filter.retirement stage=empty retired/created source=8/8 scratch=8/8 output=8/8 ok=1\n'
            'filter.reference scale=2 pixels=13441 max_linear_byte_error=4\n'
            'filter.staged phase=resized uploads=11 rgba_bytes=996\n'
            'filter.retirement stage=closed retired/created source=10/10 scratch=10/10 output=10/10 ok=1\n'
            'S2 filter: CPU reference, alpha, edges, nearest/linear, UI clip, scale, IDs, budgets, retirement passed\n')


PIXELS = evidence()
LOG = LAYER + '\n' + PIXELS


class FilterValidation(unittest.TestCase):
    def test_loader_required(self):
        check(LOG)
        check(LOG.replace(REPLACEMENT, 'INFO | LAYER: loader trace\n' + REPLACEMENT))
        for log in (LAYER, PIXELS, 'Found VK_LAYER_KHRONOS_validation manifest\n' + PIXELS):
            with self.assertRaises(ValueError):
                check(log)

    def test_diagnostic_wins_over_pixels(self):
        for message in ('Validation Error', 'VUID-VkShaderModuleCreateInfo-pCode-08740',
                        'SYNC-HAZARD-READ-AFTER-WRITE', 'Validation Warning'):
            with self.assertRaisesRegex(ValueError, 'diagnostics'):
                check(f'{LAYER}\n{message}\n{PIXELS}')

    def test_replacement_required(self):
        for invalid in ('', REPLACEMENT * 2, REPLACEMENT.replace('1120', '11200'),
                        REPLACEMENT.replace('error=1', 'error=5')):
            with self.assertRaisesRegex(ValueError, r'filter\.replacement'):
                check(LOG.replace(REPLACEMENT, invalid))

    def test_residency_required(self):
        for old, new in (('uploads=2', 'uploads=4'), ('bytes=420', 'bytes=280'),
                         ('bytes=996', 'bytes=1024'), ('phase=budgets', 'phase=mixed'),
                         ('filter.staged phase=mixed', 'stale')):
            with self.assertRaisesRegex(ValueError, r'filter\.staged'):
                check(LOG.replace(old, new))

    def test_complete_ordered_evidence(self):
        lines = PIXELS.splitlines(keepends=True)
        for i, line in enumerate(lines):
            for copies in (0, 2):
                with self.subTest(index=i, copies=copies), self.assertRaises(ValueError):
                    check(LAYER + '\n' + ''.join(lines[:i] + [line] * copies + lines[i + 1:]))
            if i and line != lines[i - 1]:
                with self.subTest(swapped=i), self.assertRaises(ValueError):
                    check(LAYER + '\n' + ''.join(lines[:i - 1] + [line, lines[i - 1]] + lines[i + 1:]))
        for extra in (PIXELS, 'filter.unknown stale=1\n', 'filter.reference scale=2 pixels=13441\n'):
            with self.assertRaises(ValueError):
                check(LOG + extra)

    def test_exact_pixels_budgets_and_retirement(self):
        for edge in (16, 239):
            check(LOG.replace('red=111', f'red={edge}').replace('error=2', 'error=0'))
        for old, new in (('3361', '3360'), ('13441', '13440'), ('scale=2', 'scale=1'),
                         ('error=2', 'error=5'), ('red=111', 'red=15'), ('red=111', 'red=240'),
                         ('frames=12', 'frames=11'), ('submissions=24', 'submissions=25'),
                         ('output=2', 'output=3'), ('expected=2', 'expected=3'),
                         ('Vulkan filter', 'DX12 filter'), ('budget exceeded', 'budget'),
                         ('source=8/8', 'source=7/8'), ('scratch=10/10', 'scratch=9/9'),
                         ('output=10/10', 'output=8/8'), ('ok=1', 'ok=0'), ('IDs, ', '')):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                check(LOG.replace(old, new, 1))

    def test_native_identity(self):
        for surface in ('win32', 'x11', 'wayland'):
            check(LAYER + '\n' + evidence('vulkan', surface), surface=surface)
        for backend, surface in (('dx12', 'win32'), ('metal', 'cocoa')):
            log = evidence(backend, surface)
            verify(log, backend)
            verify(log, backend, surface=surface)
            with self.assertRaises(ValueError):
                verify(evidence(backend, 'x11'), backend)
            with self.assertRaises(ValueError):
                verify(log, backend, surface='x11')
        with self.assertRaises(ValueError):
            check(LOG, surface='wayland')
        for old, new in (('x11', 'cocoa'), ('requested=vulkan', 'requested=dx12'),
                         ('actual=vulkan', 'actual=metal'), ('Test GPU 1', ''),
                         ('generation=1', 'generation=0'), ('fallback=', 'fallback=software'),
                         ('software=0', 'software=2')):
            with self.subTest(old=old), self.assertRaises(ValueError):
                check(LOG.replace(old, new))

    def test_software_requires_opt_in_and_is_never_metal(self):
        software = LOG.replace('software=0', 'software=1')
        with self.assertRaises(ValueError):
            check(software)
        check(software, allow_software=True)
        dx12 = evidence('dx12', 'win32').replace('software=0', 'software=1')
        with self.assertRaises(ValueError):
            verify(dx12, 'dx12')
        verify(dx12, 'dx12', allow_software=True)
        with self.assertRaises(ValueError):
            verify(evidence('metal', 'cocoa'), 'metal', allow_software=True)
        metal = evidence('metal', 'cocoa').replace('software=0', 'software=1')
        for allowed in (True, False):
            with self.assertRaises(ValueError):
                verify(metal, 'metal', allow_software=allowed)


if __name__ == '__main__':
    unittest.main()
