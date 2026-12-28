"""Desktop lease matrix for H2, Dock and T5. No real process, mutex or display."""
from contextlib import contextmanager
from itertools import product
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from benchmark_lease_fixture_test import BUSY, identity, lease

SHADER = 'lab_shader_probe.exe'
DOCK = 'lab_dock_placement.exe'
BACKENDS = ('dx12', 'vulkan')
MODES = ('normal', 'minimized', 'maximized', 'fullscreen')
PROBES = {SHADER: (6, 6), DOCK: (3, 8), 'lab_progress_optical.exe': (6, 1)}


class LiveEffectLease(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        for name in PROBES:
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

    def verify(self, name, bad=None, change=False):
        path = self.root / name
        code, count = PROBES[name]
        self.events.clear()
        self.child.reset_mock()
        folders = set()

        def refuse(args, **options):
            self.assertEqual(self.events, ['enter'])
            self.assertEqual(options, dict(capture_output=True, timeout=5, stdin=subprocess.DEVNULL))
            self.assertEqual(args[0], str(path))
            if name == SHADER:
                live = Path(args[3])
                self.assertEqual(live.name, 'progress.cglive')
                self.assertTrue(live.is_absolute() and live.parent.is_dir())
                self.assertFalse(live.exists())
                folders.add(live.parent)
            if change and self.child.call_count == count:
                path.write_bytes(b'changed')
            end = b'\n' if self.child.call_count % 2 else b'\r\n'
            return subprocess.CompletedProcess(args, *(bad or (code, b'', BUSY + end)))

        self.child.side_effect = refuse
        try:
            report = lease.verify(path)
        finally:
            self.assertEqual(self.events, ['enter', 'leave'])
            self.assertFalse(any(folder.exists() for folder in folders))
        actual = [call.args[0][1:] for call in self.child.call_args_list]
        self.assertEqual(report, dict(binary=identity(path), checks=[dict(args=a, exit=code) for a in actual]))
        if name == SHADER:
            folder, = folders
            expected = [[b, '--watch-effect', str(folder / 'progress.cglive'), *suffix]
                        for b, suffix in product(BACKENDS, ([], ['--measure'], ['--reject-target']))]
        elif name == DOCK:
            expected = [list(args) for args in product(BACKENDS, ('win32',), MODES)]
        else:
            expected = [['lease-check']]
        self.assertCountEqual(actual, expected)

    def test_probe_matrices_in_one_lease(self):
        for name in PROBES:
            self.verify(name)

    def test_exact_busy_exit_and_stderr(self):
        busy = BUSY + b'\n'
        for name, (code, count) in PROBES.items():
            for bad in [(3 if code == 6 else 6, b'', busy), (0, b'', busy), (code, busy, b''),
                        (code, b'\n', busy), (code, b'', BUSY), (code, b'', busy + b'warning\n')]:
                with self.subTest(name=name, bad=bad), self.assertRaises(ValueError):
                    self.verify(name, bad)
                self.child.assert_called_once()
            with self.assertRaises(ValueError):
                self.verify(name, change=True)
            self.assertEqual(self.child.call_count, count)

    def test_unsupported_options_never_launch(self):
        for name, options in product(PROBES, [dict(reserve=True), dict(mixed=True), dict(reserve=True, mixed=True)]):
            with self.assertRaises(ValueError):
                lease.verify(self.root / name, **options)
        self.child.assert_not_called()


if __name__ == '__main__':
    unittest.main()
