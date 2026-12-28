"""The replay driver must pair the binaries and fail closed, even without a desktop."""
from pathlib import Path
import json
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import check_markdown_probe as driver


class CommandTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.bin = Path(directory.name)
        self.output = self.bin / 'result'
        self.paths = [self.bin / ('lab_markdown_' + k) for k in ('probe', 'roundtrip')]
        for path in self.paths:
            path.write_bytes(path.name.encode())

    def run_pair(self):
        with patch.object(driver.sys, 'platform', 'linux'):
            return driver.run(self.bin, 'vulkan', 'wayland', False, self.output)

    def test_platform(self):
        for system, renderer, surface in [('linux', 'vulkan', None), ('win32', 'vulkan', 'wayland'),
                                           ('linux', 'dx12', 'x11'), ('darwin', 'dx12', None)]:
            with self.subTest(system=system), self.assertRaises(ValueError):
                driver.environment(system, renderer, surface)
        self.assertEqual(driver.environment('darwin', 'metal', None)['CGPUI_RENDERER'], 'metal')
        self.assertEqual(driver.environment('win32', 'dx12', None)['CGPUI_RENDERER'], 'dx12')

    @patch.object(driver, 'check', return_value={'physical_input': False})
    @patch.object(driver.subprocess, 'run')
    def test_paired_run(self, launch, validate):
        def execute(command, *, env, stdout, stderr, timeout, check):
            self.assertEqual(command[1:], ['vulkan'])
            self.assertEqual(env['CGPUI_RENDERER'], 'vulkan')
            self.assertEqual(env['CGPUI_LINUX_BACKEND'], 'wayland')
            self.assertTrue(check and 0 < timeout <= 90)
            stderr.write(b'not evidence\n')
            stdout.write(Path(command[0]).read_bytes())

        launch.side_effect = execute
        with patch.dict(driver.os.environ, CGPUI_RENDERER='auto', CGPUI_LINUX_BACKEND='x11'):
            result = self.run_pair()
            self.assertEqual(driver.os.environ['CGPUI_RENDERER'], 'auto')
        validate.assert_called_once_with(*(p.name for p in self.paths), 'vulkan', False)
        self.assertFalse(result['physical_input'])
        self.assertEqual(result['requested_surface'], 'wayland')
        self.assertEqual(len(set(result['sha256'].values())), 2)
        self.assertEqual(json.loads((self.output / 'report.json').read_text()), result)
        with self.assertRaises(FileExistsError):
            self.run_pair()
        self.assertEqual(launch.call_count, 2)

    @patch.object(driver.subprocess, 'run')
    def test_failed_run_retains_logs_only(self, launch):
        launch.side_effect = [None, subprocess.CalledProcessError(4, 'roundtrip')]
        with self.assertRaises(subprocess.CalledProcessError):
            self.run_pair()
        self.assertTrue((self.output / 'roundtrip.stderr').is_file())
        self.assertFalse((self.output / 'report.json').exists())

    @patch.object(driver.subprocess, 'run')
    def test_swapped_executable(self, launch):
        launch.side_effect = lambda *_args, **_kwargs: self.paths[0].write_bytes(b'rebuilt')
        with self.assertRaisesRegex(ValueError, 'binary changed'):
            self.run_pair()
        self.assertFalse((self.output / 'report.json').exists())


if __name__ == '__main__':
    unittest.main()
