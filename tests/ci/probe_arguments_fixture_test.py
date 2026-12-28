"""The held desktop lease must not mask a parser accepting an invalid command."""
from contextlib import contextmanager, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from benchmark_lease_fixture_test import BUSY, DAMAGE, THEME, identity, lease

OPTICAL = 'lab_progress_optical.exe'
USAGE = {
    OPTICAL: b'Usage: lab_progress_optical CLOCK_ID ([A-Za-z0-9_-]{1,64})',
    DAMAGE: b'usage: lab_vulkan_damage verify|full|partial|plain-full|plain-partial [mixed]',
    THEME: b'lab_static_theme BACKEND stable|alternate plain|observed [reserve]',
}


class ArgumentTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        for name in (*USAGE, 'lab_shader_probe.exe', 'lab_dock_placement.exe', 'other.exe'):
            (self.root / name).write_bytes(b'fixture')
        self.events = []
        self.enterContext(patch.object(lease, 'exclusive', self.exclusive))
        self.child = self.enterContext(patch.object(lease.subprocess, 'run'))

    @contextmanager
    def exclusive(self):
        self.events.append('enter')
        try:
            yield
        finally:
            self.events.append('leave')

    def test_invalid_arguments_only_with_one_lease(self):
        for name, expected in [
                (OPTICAL, [[], [''], ['two words'], ['bad?'], ['a' * 65], ['a', 'b']]),
                (DAMAGE, [[], ['mixed'], ['verify', 'invalid'], ['partial', 'mixed', 'mixed']]),
                (THEME, [[], ['dx12', 'stable'], ['vulkan', 'stable', 'plain', 'mixed'],
                         ['metal', 'stable', 'plain'], ['dx12', 'unknown', 'plain'], ['vulkan', 'stable', 'unknown']])]:
            path = self.root / name
            self.events.clear()
            self.child.reset_mock()

            def refuse(args, **options):
                self.assertEqual(self.events, ['enter'])
                self.assertEqual(options, dict(capture_output=True, timeout=5, stdin=subprocess.DEVNULL))
                self.assertEqual(args[0], str(path))
                end = b'\n' if self.child.call_count % 2 else b'\r\n'
                err = b'' if name == THEME and len(args) == 4 else USAGE[name] + end
                return subprocess.CompletedProcess(args, 2, b'', err)

            self.child.side_effect = refuse
            with patch.object(sys, 'argv', ['verify', str(path), '--invalid-args']), redirect_stdout(StringIO()) as out:
                self.assertEqual(lease.main(), 0)
            self.assertEqual(self.events, ['enter', 'leave'])
            self.assertEqual([c.args[0][1:] for c in self.child.call_args_list], expected)
            self.assertEqual(json.loads(out.getvalue()), dict(binary=identity(path),
                             checks=[dict(args=options, exit=2) for options in expected]))

    def test_unsupported_workload_or_probe_never_launches(self):
        for name, options in [(THEME, dict(reserve=True)), (DAMAGE, dict(mixed=True)), ('lab_shader_probe.exe', {}),
                              ('lab_dock_placement.exe', {}), ('other.exe', {})]:
            with self.subTest(name=name), self.assertRaises(ValueError):
                lease.verify(self.root / name, invalid_args=True, **options)
        self.child.assert_not_called()
        self.assertEqual(self.events, [])

    def test_reject_busy_wrong_diagnostic_or_partial_output(self):
        usage = USAGE[OPTICAL] + b'\n'
        for code, out, err in [(6, b'', BUSY + b'\n'), (0, b'', usage), (2, b'', b''), (2, b'', usage * 2),
                               (2, b'started', usage), (2, b'', BUSY + b'\n')]:
            self.child.return_value = subprocess.CompletedProcess([], code, out, err)
            with self.subTest(code=code, err=err), self.assertRaises(ValueError):
                lease.verify(self.root / OPTICAL, invalid_args=True)
        self.assertEqual(self.child.call_count, 6)

    def test_timeout_does_not_start_the_next_invalid_case(self):
        self.child.side_effect = subprocess.TimeoutExpired(['optical'], 5)
        with self.assertRaises(subprocess.TimeoutExpired):
            lease.verify(self.root / OPTICAL, invalid_args=True)
        self.child.assert_called_once()
        self.assertEqual(self.events, ['enter', 'leave'])


if __name__ == '__main__':
    unittest.main()
