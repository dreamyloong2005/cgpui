"""DX12 log evidence cannot be replaced by the CPU or Vulkan path."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
from external_image_validation_fixture_test import LOG, RECOVERY, LAYER
from external_queue_validation_fixture_test import BLOCKED, HIDDEN, RETIRED, PASSED, WIN
from external_dx12_probe import check_dx12
import check_external_image_probe as probe

DEVICE = 'surface=win32 requested=dx12 actual=3 adapter=Test GPU software=0 fallback=\n'
BASE = (LOG.replace(LAYER + '\n', '').replace('external.rejected reason=device\n', '')
        .replace('surface=x11 requested=vulkan actual=1', 'surface=win32 requested=dx12 actual=3'))
REMOVED = (RECOVERY.replace(LAYER + '\n', '').replace('simulated-vulkan-submit-loss', 'dx12-test-device-removal')
           .replace('retired=5', 'retired=3'))
TILE = 'external.reference frame={} visible=1 scale=1 pixels=912 max_linear_byte_error=0\n'
QUEUE = (DEVICE + BLOCKED.format(timeout='') + HIDDEN + RETIRED + TILE.format(0) + TILE.format(73)
         + 'external.rejected reason=expired\n' + TILE.format(0) + TILE.format(95) + HIDDEN
         + 'external.queue.dx12.recovery generation=1->2 sentinel=1 expired=1 retired=2\n' + PASSED)


class ExternalDx12Validation(unittest.TestCase):
    def test_require_exact_sequence_in_each_mode(self):
        for mode, log in (({}, BASE), ({'recovery': True}, REMOVED), ({'queue': True}, QUEUE)):
            check_dx12(log.replace('\n', '\r\n'), **mode)
            lines = log.splitlines()
            for i, line in enumerate(lines):
                for replacement in ([], [line, line]):
                    with self.subTest(index=i, mode=mode), self.assertRaises(ValueError):
                        check_dx12('\n'.join(lines[:i] + replacement + lines[i+1:]), **mode)
        for log in (WIN, LOG, BASE, RECOVERY, REMOVED, QUEUE + 'D3D12 ERROR\n'):
            with self.assertRaises(ValueError):
                check_dx12(log, queue=True)
        for text in ('expired=1', 'sentinel=1', 'retired=2', 'generation=1->2', 'frame=173', 'frame=73',
                     'frame=95', 'error=1', 'pixels=912', 'software=0', 'watchdog=0', 'blocked_frames=3'):
            with self.subTest(text=text), self.assertRaises(ValueError):
                check_dx12(QUEUE.replace(text, text + '0', 1), queue=True)

    def test_hardware_only_and_bounded_launch(self):
        exe = Path('lab_external_image.exe')
        argv = [str(exe), '--dx12']
        with (patch('external_dx12_probe.subprocess.run') as launch, patch.object(sys, 'platform', 'win32'),
              redirect_stdout(StringIO()), redirect_stderr(StringIO())):
            with self.assertRaises(SystemExit):
                probe.main(argv + ['--allow-software'])
            with patch.object(sys, 'platform', 'linux'), self.assertRaises(SystemExit):
                probe.main(argv + ['--queue'])
            launch.assert_not_called()
            for opts, log in (([], BASE), (['--recovery'], REMOVED), (['--queue'], QUEUE)):
                launch.return_value = subprocess.CompletedProcess([], 0, log)
                self.assertEqual(probe.main(argv + opts), 0)
                self.assertEqual(launch.call_args.args[0], [str(exe.resolve()), 'dx12', *opts])
                self.assertEqual(launch.call_args.kwargs['env']['CGPUI_RENDERER'], 'dx12')
                self.assertEqual(launch.call_args.kwargs['timeout'], 60)
            launch.return_value = subprocess.CompletedProcess([], 8, QUEUE)
            self.assertEqual(probe.main(argv + ['--queue']), 1)
            launch.side_effect = subprocess.TimeoutExpired([], 60)
            self.assertEqual(probe.main(argv + ['--queue']), 1)


if __name__ == '__main__':
    unittest.main()
