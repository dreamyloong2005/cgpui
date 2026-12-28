"""CPU-only fixtures for the S6 gated Vulkan writer; never launch the native probe."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import check_external_image_probe as probe

LAYER = 'INFO | LAYER: Inserted device layer "VK_LAYER_KHRONOS_validation"\n'
DEVICE = 'surface=x11 requested=vulkan actual=1 adapter=Test GPU software=0 fallback=\n'
TIMEOUT = 'external.queue simulated_acquire_timeout=1\n'
BLOCKED = """external.reference frame=0 visible=1 scale=1 pixels=912 max_linear_byte_error=0
external.rejected reason=queue-alias
external.reference frame=0 visible=1 scale=1 pixels=912 max_linear_byte_error=1
{timeout}external.reference frame=0 visible=1 scale=2 pixels=3216 max_linear_byte_error=0
external.reference frame=0 visible=1 scale=1 pixels=912 max_linear_byte_error=0
external.queue blocked_frames=3 resize=1 watchdog=0
external.reference frame=173 visible=1 scale=2 pixels=3216 max_linear_byte_error=1
"""
LOSS = """external.rejected reason=expired
external.queue simulated_counter_loss=1 generation=1->2 bindings=2
"""
HIDDEN = 'external.reference frame=0 visible=0 scale=1 pixels=912 max_linear_byte_error=0\n'
RETIRED = 'external.queue created=1 retired=1 recorded=1 errors=0\n'
PASSED = 'scene3d.external: independent queue passed\n'
LINUX = LAYER + DEVICE + BLOCKED.format(timeout='') + HIDDEN + RETIRED + PASSED
WIN_CYCLE = BLOCKED.format(timeout=TIMEOUT)
WIN = (LAYER + DEVICE.replace('x11', 'win32') + WIN_CYCLE + LAYER + LOSS + RETIRED
       + WIN_CYCLE + HIDDEN + RETIRED + PASSED)


class ExternalQueueValidation(unittest.TestCase):
    def test_complete_cycles_only(self):
        probe.check(LINUX.replace('x11', 'wayland'), 'wayland', queue=True)
        probe.check((LAYER * 2 + WIN.replace(LAYER, '')).replace('\n', '\r\n'), 'win32', queue=True)
        for log, surface in ((WIN, 'win32'), (LINUX, 'x11')):
            probe.check(log, surface, queue=True)
            lines = log.splitlines()
            for i, line in enumerate(lines):
                for replacement in ([], [line, line]):
                    with self.subTest(surface=surface, index=i, copies=len(replacement)), self.assertRaises(ValueError):
                        probe.check('\n'.join(lines[:i] + replacement + lines[i+1:]), surface, queue=True)
            for extra in ('VUID-vkQueueSubmit', 'SYNC-HAZARD-WRITE-AFTER-READ', 'Validation Warning',
                          'Validation Error', 'external mismatch x=1', 'Queue 95: pending()', 'external.queue unknown'):
                with self.subTest(extra=extra), self.assertRaises(ValueError):
                    probe.check(log + extra, surface, queue=True)
        for bad in (WIN.replace(LOSS, HIDDEN).replace(HIDDEN + RETIRED + PASSED, LOSS + RETIRED + PASSED),
                    WIN.replace(WIN_CYCLE + LAYER + LOSS + RETIRED, LAYER), LINUX.replace(HIDDEN, LOSS),
                    LINUX.replace(RETIRED, TIMEOUT + RETIRED), LINUX.replace(HIDDEN + RETIRED, RETIRED + HIDDEN)):
            with self.assertRaises(ValueError):
                probe.check(bad, queue=True)

    def test_platform_metrics_and_evidence(self):
        for old, new in (
                ('requested=vulkan', 'requested=dx12'), ('actual=1', 'actual=3'), ('adapter=Test GPU', 'adapter='),
                ('software=0', 'software=1'), ('fallback=', 'fallback=other'), ('win32', 'x11'),
                ('frame=173', 'frame=172'), ('pixels=912', 'pixels=911'), ('3216', '3215'),
                ('visible=0', 'visible=1'), ('scale=2', 'scale=1'), ('error=1', 'error=2'),
                ('queue-alias', 'alias'), ('simulated_acquire_timeout=1', 'simulated_acquire_timeout=0'),
                ('blocked_frames=3', 'blocked_frames=2'), ('resize=1', 'resize=0'), ('watchdog=0', 'watchdog=1'),
                ('reason=expired', 'reason=foreign'), ('simulated_counter_loss=1', 'simulated_counter_loss=0'),
                ('1->2', '1->3'), ('bindings=2', 'bindings=1'), ('created=1', 'created=2'),
                ('retired=1', 'retired=0'), ('recorded=1', 'recorded=2'), ('errors=0', 'errors=1'),
                ('independent queue passed', 'independent queue passed?')):
            with self.subTest(change=old), self.assertRaises(ValueError):
                probe.check(WIN.replace(old, new, 1), 'win32', queue=True)
        for flags in ({}, {'recovery': True}, {'recovery': True, 'queue': True}, {'allow_software': True, 'queue': True}):
            with self.assertRaises(ValueError):
                probe.check(WIN, 'win32', **flags)

    def test_cli_selects_only_hardware_queue_probe(self):
        exe = Path('lab_external_image')
        argv = [str(exe), '--queue']
        with (patch('vulkan_probe.subprocess.run') as launch, patch.object(sys, 'platform', 'linux'),
              patch.dict(probe.os.environ, CGPUI_LINUX_BACKEND='auto'),
              redirect_stdout(StringIO()), redirect_stderr(StringIO())):
            for flag in ('--allow-software', '--recovery'):
                with self.assertRaises(SystemExit):
                    probe.main(argv + [flag])
            launch.assert_not_called()
            for code, output, status in ((0, LINUX, 0), (0, WIN, 1), (8, LINUX, 1), (0, LINUX[:-2], 1)):
                launch.return_value = subprocess.CompletedProcess([], code, output)
                self.assertEqual(probe.main(argv), status)
            self.assertEqual(launch.call_args.args[0], [str(exe.resolve()), 'vulkan', '--queue'])
            with patch.dict(probe.os.environ, CGPUI_LINUX_BACKEND='wayland'):
                launch.return_value = subprocess.CompletedProcess([], 0, LINUX)
                self.assertEqual(probe.main(argv), 1)
            with patch.object(sys, 'platform', 'win32'):
                launch.return_value = subprocess.CompletedProcess([], 0, WIN)
                self.assertEqual(probe.main(argv), 0)


if __name__ == '__main__':
    unittest.main()
