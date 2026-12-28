"""Only the newly linked probe may be exercised, and only with explicit opt-in."""
import os
from pathlib import Path
from subprocess import CompletedProcess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
from size_tools import studio_msvc_crash_run as trial
from size_tools.studio_msvc_files import digest, write

OUTPUT = b'code=e0475055 rvas=00001234,00002345,00003456,00004567\n'


class CrashRunTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.exe = self.root / 'bin/studio_crash_probe.exe'
        write(self.exe, b'probe')
        self.sha = digest(self.exe)
        self.enterContext(patch.dict(os.environ, {'CGPUI_STUDIO_CRASH_PROBE': '1', 'CGPUI_OTHER': '1'}))
        self.sub = self.enterContext(patch.object(trial.subprocess, 'run', side_effect=self.child))

    def child(self, args, *, env, cwd, **kwargs):
        self.assertEqual(args[0], self.exe)
        self.assertEqual(cwd, self.exe.parent)
        self.assertNotIn('CGPUI_OTHER', env)
        self.assertFalse(kwargs.get('shell'))
        self.assertLessEqual(kwargs['timeout'], 30)
        self.assertTrue(kwargs['capture_output'])
        key = env.get('CGPUI_STUDIO_CRASH_PROBE')
        if len(args) == 1:
            return CompletedProcess(args, 0, b'dock=ok\n', b'')
        if args[1:] != ['--controlled-exception']:
            return CompletedProcess(args, 2, b'', b'')
        if key != '1':
            return CompletedProcess(args, 3, b'', b'')
        return CompletedProcess(args, 0xe0475055, OUTPUT, b'')

    def test_two_independent_switches_and_normal_control(self):
        records, frames = trial.observe(self.root, self.sha, enabled=True)
        self.assertEqual(frames, [0x1234, 0x2345, 0x3456, 0x4567])
        self.assertEqual(self.sub.call_count, 6)
        self.assertEqual([r['exit_code'] for r in records], [0, 2, 3, 3, 0, 0xe0475055])
        self.assertEqual([c.kwargs['env'].get('CGPUI_STUDIO_CRASH_PROBE')
                          for c in self.sub.call_args_list], [None, None, None, '10', '1', '1'])
        self.assertEqual(records[-1]['stdout'], OUTPUT.decode())
        self.assertEqual((self.root / 'exception.stdout').read_bytes(), OUTPUT)

    def test_disabled_bad_digest_and_extra_file_do_not_launch(self):
        for enabled, expected in [(False, self.sha), (1, self.sha), (True, 'wrong')]:
            with self.assertRaises(ValueError):
                trial.observe(self.root, expected, enabled=enabled)
        write(self.exe.with_suffix('.pdb'), b'no')
        with self.assertRaises(ValueError):
            trial.observe(self.root, self.sha, enabled=True)
        self.sub.assert_not_called()

    def test_stop_on_changed_image_even_after_last_launch(self):
        def change(*args, **kwargs):
            result = self.child(*args, **kwargs)
            if result.stdout == OUTPUT:
                self.exe.write_bytes(b'changed')
            return result
        self.sub.side_effect = change
        with self.assertRaisesRegex(ValueError, 'probe'):
            trial.observe(self.root, self.sha, enabled=True)

    def test_early_failure_stops_before_arming(self):
        self.sub.side_effect = None
        self.sub.return_value = CompletedProcess([], 0, b'dock=ok\n', b'surprise')
        with self.assertRaises(ValueError):
            trial.observe(self.root, self.sha, enabled=True)
        self.assertEqual(self.sub.call_count, 1)

    def test_reject_wrong_exit_extra_output_and_malformed_rvas(self):
        for output in (b'', OUTPUT + b'\n', OUTPUT.upper(), OUTPUT.replace(b'55 ', b'54 '),
                       OUTPUT.replace(b'0000', b'0'), OUTPUT.replace(b'00001234,', b''),
                       OUTPUT.replace(b'00001234', b'00000000'), OUTPUT[:-1] + b',00004567' * 30 + b'\n'):
            with self.subTest(output=output), self.assertRaises(ValueError):
                trial.parse(output, 0xe0475055)
        with self.assertRaises(ValueError):
            trial.parse(OUTPUT, 0)
