"""Exercise the S6 Vulkan evidence gate without creating native devices."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import check_native_probe as probe

LAYER = 'INFO | LAYER: Inserted device layer "VK_LAYER_KHRONOS_validation"'
LOG = f"""{LAYER}
surface=x11 requested=vulkan actual=vulkan adapter=Test GPU generation=1 software=0 fallback=
native.reference scale=1 pixels=8192 max_linear_byte_error=0
native.allocations output=4 expected=4
native.rejected reason=targets
native.rejected reason=pixels
native.allocations output=4 expected=4
native.reference scale=1 pixels=8192 max_linear_byte_error=1
native.uncaptured frames=12 callbacks=48
native.reference scale=1 pixels=8192 max_linear_byte_error=0
native.allocations output=4 expected=4
native.retirement stage=empty retired/created output=4/4 ok=1
native.reference scale=2 pixels=32768 max_linear_byte_error=1
native.allocations output=8 expected=8
{LAYER}
native.rejected reason=foreign-device
native.orphan expired=1 callbacks=0
native.retirement stage=closed retired/created output=8/8 ok=1
native.rejected reason=expired
native.reference scale=1 pixels=4096 max_linear_byte_error=0
native.retirement stage=reopened retired/created output=9/9 ok=1
S6 native: callbacks, UI composition, budgets, device affinity and retirement passed
"""


class NativeValidation(unittest.TestCase):
    def test_reject_incomplete_evidence(self):
        probe.check(LOG, 'x11')
        probe.check(LOG.replace('x11', 'win32').replace('\n', '\r\n'), 'win32')
        probe.check((LAYER + '\n') * 2 + LOG.replace(LAYER, ''))
        lines = LOG.splitlines()
        for i, line in enumerate(lines):
            for replacement in ([], [line, line]):
                if line == LAYER and replacement:
                    continue  # The loader may log more than one line per device.
                with self.subTest(index=i, replacement=replacement), self.assertRaises(ValueError):
                    probe.check('\n'.join(lines[:i] + replacement + lines[i+1:]))
        for before, after in (
                (LAYER, 'Requested VK_LAYER_KHRONOS_validation'), ('x11', 'wayland'),
                ('requested=vulkan', 'requested=dx12'), ('actual=vulkan', 'actual=1'),
                ('generation=1', 'generation=2'), ('generation=1 ', ''),
                ('adapter=Test GPU', 'adapter='), ('software=0', 'software=1'), ('fallback=', 'fallback=cpu'),
                ('scale=2', 'scale=1'), ('8192', '8191'), ('32768', '32767'), ('4096', '4095'),
                ('error=1', 'error=2'), ('error=0', 'error=0.1'), ('expected=4', 'expected=5'),
                ('output=8 ', 'output=7 '), ('reason=targets', 'reason=pixels'), ('callbacks=48', 'callbacks=47'),
                ('frames=12', 'frames=11'), ('foreign-device', 'expired'), ('output=4/4', 'output=3/4'),
                ('expired=1', 'expired=0'), ('callbacks=0', 'callbacks=1'),
                ('output=8/8', 'output=7/7'), ('output=9/9', 'output=9/10'), ('ok=1', 'ok=0'),
                ('stage=closed', 'stage=reopened'), ('retirement passed', 'retirement passed?')):
            with self.subTest(change=before), self.assertRaises(ValueError):
                probe.check(LOG.replace(before, after, 1), 'x11')
        for diagnostic in ('Validation Error', 'Validation Warning', 'vuid-vkCmdDraw', 'SYNC-HAZARD'):
            with self.assertRaises(ValueError):
                probe.check(LOG + diagnostic)
        lines[-2], lines[-1] = lines[-1], lines[-2]
        with self.assertRaises(ValueError):
            probe.check('\n'.join(lines))

    def test_runner_arguments_and_software_opt_in(self):
        software = LOG.replace('x11', 'wayland').replace('software=0', 'software=1')
        with (patch.object(probe, 'run', return_value=0) as run, patch.object(sys, 'platform', 'linux'),
              patch.dict(probe.os.environ, CGPUI_LINUX_BACKEND='wayland')):
            self.assertEqual(probe.main(['lab_native_probe', '--allow-software']), 0)
            self.assertEqual(run.call_args.args[:3], ('S6', Path('lab_native_probe'), ['--allow-software']))
            run.call_args.args[3](software)
            with self.assertRaises(ValueError):
                run.call_args.args[3](LOG)
            self.assertEqual(probe.main(['lab_native_probe']), 0)
            self.assertEqual(run.call_args.args[2], [])
            with self.assertRaises(ValueError):
                run.call_args.args[3](software)


if __name__ == '__main__':
    unittest.main()
