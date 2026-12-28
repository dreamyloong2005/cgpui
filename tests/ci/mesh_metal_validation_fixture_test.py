"""Synthetic stdout tests for the S3 log checker; never run or certify a native GPU."""
import io
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
from check_mesh_metal import check, main

REFERENCE = 'mesh.reference scale=1 pixels=9520 max_linear_byte_error=2\n'
ALLOCATIONS = 'mesh.allocations color=4 depth=4 expected=4\n'
BUDGET = 'mesh.rejected Metal mesh target budget exceeded\n'
LOG = ('surface=cocoa requested=metal actual=metal adapter=Apple Test GPU generation=1 software=0 fallback=\n'
       f'{REFERENCE * 2}{ALLOCATIONS}{REFERENCE * 2}{ALLOCATIONS}{REFERENCE * 2}{ALLOCATIONS}'
       'mesh.uncaptured frames=12 reuses=48\n'
       f'{ALLOCATIONS}{REFERENCE}{BUDGET}{BUDGET}{REFERENCE}'
       'mesh.rejected Missing Metal mesh target\n'
       f'{REFERENCE}'
       'mesh.target recovered=1 renders=4 reuses=64\n'
       f'{ALLOCATIONS}'
       'mesh.retirement stage=empty retired/created color=4/4 depth=4/4 ok=1\n'
       'mesh.reference scale=2 pixels=38080 max_linear_byte_error=4\n'
       'mesh.retirement stage=closed retired/created color=8/8 depth=8/8 ok=1\n'
       'S3 mesh: vertex and fragment programs, depth, ranges, blend, UI clip and reuse passed\n')


class MeshMetalLog(unittest.TestCase):
    def test_complete_ordered_evidence(self):
        check(LOG)
        check('Building lab_mesh_probe\n' + LOG.replace('\n', '\r\n'))
        check(LOG.replace('error=2', 'error=0').replace('error=4', 'error=0'))
        lines = LOG.splitlines(keepends=True)
        for i, line in enumerate(lines):
            for copies in (0, 2):
                with self.subTest(index=i, copies=copies), self.assertRaises(ValueError):
                    check(''.join(lines[:i] + [line] * copies + lines[i + 1:]))
            if i and lines[i - 1] != line:
                with self.subTest(swapped=i), self.assertRaises(ValueError):
                    check(''.join(lines[:i - 1] + [line, lines[i - 1]] + lines[i + 1:]))
        for extra in (LOG, 'mesh.unknown status=ok\n', '  mesh.target recovered=1\n', 'S3 recovery mode=dx12\n'):
            with self.assertRaises(ValueError):
                check(LOG + extra)

    def test_cocoa_hardware_only(self):
        for old, new in (('cocoa', 'win32'), ('requested=metal', 'requested=vulkan'), ('actual=metal', 'actual=2'),
                         ('Apple Test GPU', ''), ('Apple Test GPU', '  '), ('generation=1', 'generation=0'),
                         ('generation=1', 'generation=2'), ('software=0', 'software=1'),
                         ('software=0', 'software=1 software=0'), ('fallback=', 'fallback=another-device')):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                check(LOG.replace(old, new))

    def test_wrong_target_retention_and_reuse(self):
        for old, new in (('9520', '9521'), ('38080', '3808'), ('scale=2', 'scale=1'),
                         ('error=2', 'error=5'), ('error=4', 'error=40'), ('depth=4 expected', 'depth=5 expected'),
                         ('frames=12', 'frames=11'), ('reuses=48', 'reuses=47'), ('budget exceeded', 'budget'),
                         ('Missing Metal', 'Missing DX12'), ('Missing Metal mesh target', 'Metal mesh target budget exceeded'),
                         ('recovered=1', 'recovered=0'), ('renders=4', 'renders=5'), ('reuses=64', 'reuses=63'),
                         ('color=4/4', 'color=3/4'), ('depth=8/8', 'depth=7/8'), ('ok=1', 'ok=0'),
                         ('UI clip and reuse passed', 'passed')):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                check(LOG.replace(old, new, 1))

    def test_diagnostics_win_over_success(self):
        for diagnostic in ('Metal API Validation Error', 'Validation Warning', 'MTLCommandBufferErrorTimeout',
                           'failed assertion: buffer', 'mesh mismatch x=3', 'Metal command buffer failed'):
            with self.subTest(diagnostic=diagnostic), self.assertRaisesRegex(ValueError, 'diagnostics'):
                check(LOG.replace(BUDGET, diagnostic + '\n' + BUDGET, 1))

    def test_log_only_cli(self):
        with patch('sys.stdin', io.StringIO(LOG)), patch('sys.stdout', io.StringIO()):
            self.assertEqual(main(['-']), 0)
        with patch.object(Path, 'read_text', return_value=LOG + LOG), patch('sys.stderr', io.StringIO()):
            self.assertEqual(main(['stale.log']), 1)
        with patch.object(Path, 'read_text', side_effect=OSError()), patch('sys.stderr', io.StringIO()):
            self.assertEqual(main(['missing.log']), 1)


if __name__ == '__main__':
    unittest.main()
