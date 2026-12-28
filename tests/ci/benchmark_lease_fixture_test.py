"""Exercise benchmark refusal checks without a native mutex, program or display."""
from contextlib import contextmanager
from itertools import product
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.dev import verify_benchmark_lease as lease
from scripts.dev.chart_pairs import identity


BUSY = b'desktop test busy: benchmark not started'
THEME = 'lab_static_theme.exe'
DAMAGE = 'lab_vulkan_damage.exe'
DAMAGE_MODES = ('verify', 'full', 'partial', 'plain-full', 'plain-partial')


class BenchmarkLease(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.path = self.root / DAMAGE
        self.path.write_bytes(b'fixture')
        self.events = []
        self.enterContext(mock.patch.object(lease, 'exclusive', self.exclusive))
        self.child = self.enterContext(mock.patch.object(lease.subprocess, 'run', side_effect=self.refuse))

    @contextmanager
    def exclusive(self):
        self.events.append('enter')
        try:
            yield
        finally:
            self.events.append('leave')

    def refuse(self, args, **options):
        self.assertEqual(self.events, ['enter'])
        self.assertEqual(options, dict(capture_output=True, timeout=5, stdin=subprocess.DEVNULL))
        self.assertIsInstance(args, list)
        self.assertEqual(args[0], str(self.path))
        newline = b'\n' if self.child.call_count % 2 else b'\r\n'
        return subprocess.CompletedProcess(args, 6, b'', BUSY + newline)

    def test_complete_matrix_in_one_lease(self):
        cases = {THEME: list(product(('dx12', 'vulkan'), ('stable', 'alternate'), ('plain', 'observed'))),
                 DAMAGE: [(m,) for m in DAMAGE_MODES]}
        for name, expected in cases.items():
            with self.subTest(name=name):
                self.path = self.root / name
                self.path.write_bytes(b'fixture')
                self.events.clear()
                self.child.reset_mock()
                report = lease.verify(self.path)
                self.assertEqual(self.events, ['enter', 'leave'])
                actual = [call.args[0][1:] for call in self.child.call_args_list]
                self.assertCountEqual(actual, [list(args) for args in expected])
                self.assertEqual(report, dict(binary=identity(self.path),
                                              checks=[dict(args=args, exit=6) for args in actual]))

    def test_reserved_theme_uses_the_same_lease(self):
        with self.assertRaises(ValueError):
            lease.verify(self.path, reserve=True)
        self.child.assert_not_called()
        self.path = self.root / THEME
        self.path.write_bytes(b'theme')
        checks = lease.verify(self.path, reserve=True)['checks']
        self.assertEqual(len(checks), 16)
        self.assertEqual([c['args'] + ['reserve'] for c in checks[:8]], [c['args'] for c in checks[8:]])
        self.assertEqual(self.events, ['enter', 'leave'])

    def test_mixed_damage_uses_the_same_lease(self):
        theme = self.root / THEME
        theme.write_bytes(b'theme')
        for path, reserve in ((theme, False), (theme, True), (self.path, True)):
            with self.assertRaises(ValueError):
                lease.verify(path, reserve=reserve, mixed=True)
        checks = lease.verify(self.path, mixed=True)['checks']
        expected = [[mode, *extra] for extra in ([], ['mixed']) for mode in DAMAGE_MODES]
        self.assertEqual(checks, [dict(args=args, exit=6) for args in expected])
        self.assertEqual([c.args[0][1:] for c in self.child.call_args_list], expected)
        self.assertEqual(self.events, ['enter', 'leave'])

    def test_reject_other_executables_before_launch(self):
        for name in ('lab_static_theme', 'lab_vulkan_damage_copy.exe', 'renamed.exe'):
            path = self.root / name
            path.write_bytes(b'fixture')
            with self.subTest(name=name), self.assertRaises(ValueError):
                lease.verify(path)
        self.child.assert_not_called()

    def test_lease_unavailable_never_launches(self):
        with mock.patch.object(lease, 'exclusive', side_effect=ValueError('busy')):
            with self.assertRaises(ValueError):
                lease.verify(self.path)
        self.child.assert_not_called()

    def test_exact_exit_and_diagnostic_required(self):
        message = BUSY + b'\n'
        for code, stdout, stderr in (
                (0, b'', message), (7, b'', message), (6, message, b''), (6, b'\n', message),
                (6, b'damage.begin\n', message), (6, b'', b''), (6, b'', BUSY),
                (6, b'', message * 2), (6, b'', b' ' + message), (6, b'', message + b'warning\n')):
            with self.subTest(code=code, stdout=stdout, stderr=stderr):
                self.child.reset_mock()
                self.events.clear()
                self.child.side_effect = [subprocess.CompletedProcess([], code, stdout, stderr)]
                with self.assertRaises(ValueError):
                    lease.verify(self.path)
                self.child.assert_called_once()
                self.assertEqual(self.events, ['enter', 'leave'])

    def test_binary_changed_on_last_check(self):
        def changed(args, **options):
            result = self.refuse(args, **options)
            if self.child.call_count == 5:
                self.path.write_bytes(b'changed')  # Same length, different contents.
            return result
        self.child.side_effect = changed
        with self.assertRaises(ValueError):
            lease.verify(self.path)
        self.assertEqual(self.events, ['enter', 'leave'])

    def test_timeout_is_propagated_after_releasing_lease(self):
        self.child.side_effect = subprocess.TimeoutExpired([str(self.path)], 5)
        with self.assertRaises(subprocess.TimeoutExpired):
            lease.verify(self.path)
        self.child.assert_called_once()
        self.assertEqual(self.events, ['enter', 'leave'])


if __name__ == '__main__':
    unittest.main()
