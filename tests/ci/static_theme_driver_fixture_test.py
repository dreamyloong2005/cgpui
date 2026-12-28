"""Synthetic Windows launch sequences only. No native process, measurement or GPU."""
from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.dev import measure_static_theme as driver
from static_theme_samples_fixture_test import fixture


class ThemeLaunch(unittest.TestCase):
    def setUp(self):
        temp = self.enterContext(tempfile.TemporaryDirectory())
        root = Path(temp)
        self.exe, self.db, self.out = root / 'test.exe', root / 'db.json', root / 'capture'
        self.exe.write_bytes(b'fixture')
        self.rows = [dict(file=f'D:/tree/tests/performance/static_theme/{unit}.cpp',
                          arguments=['cl', '/MT', '/O2', '/DNDEBUG']) for unit in ('native', 'trace', 'scene')]
        self.db.write_text(json.dumps(self.rows))
        self.desktop = dict(ac_line=1, session='unlocked', remote=False, power_scheme='test',
                            screen=dict(width=1280, height=720, dpi=120, refresh_hz=60, monitors=1))
        self.host = self.enterContext(mock.patch.object(driver.host, 'sample', return_value=self.desktop))
        self.enterContext(mock.patch.object(driver.host, 'environment', return_value={}))
        self.enterContext(mock.patch.dict(driver.os.environ, CGPUI_VULKAN_PARTIAL_REDRAW='1'))
        self.child = self.enterContext(mock.patch.object(driver.subprocess, 'run', side_effect=self.emit))
        self.enterContext(redirect_stdout(StringIO()))

    def emit(self, args, *, env, stdout, **kwargs):
        self.assertNotIn('CGPUI_VULKAN_PARTIAL_REDRAW', env)
        self.assertEqual(env['CGPUI_RENDERER'], args[1])
        stdout.write(fixture(args[2], int(args[3] == 'observed')).encode())
        return subprocess.CompletedProcess(args, 0)

    def record(self, **kwargs):
        return driver.record(self.exe, self.db, self.out, 'dx12', **kwargs)

    def test_launch_order_receipts_and_observer(self):
        for observed in (False, True):
            self.out = self.out.with_name(str(observed))
            self.child.reset_mock()
            result = self.record(observed=observed)
            report = json.loads((self.out / 'report.json').read_bytes())
            self.assertEqual(report['summary'], result)
            self.assertEqual(result['identity']['observed'], int(observed))
            self.assertEqual(result['paired']['pairs'], 6)
            params = [call.args[0][2:] for call in self.child.call_args_list]
            expected = [[mode, 'observed' if observed else 'plain'] for mode in driver.samples.ORDER * 3]
            self.assertEqual(params, expected)
            for receipt in report['evidence']:
                self.assertEqual(driver.identity(self.out / receipt['raw']['name']), receipt['raw'])
            with self.assertRaises(FileExistsError):
                self.record()

    def test_reject_before_launch(self):
        for pairs in (4, 7, 32):
            with self.assertRaises(ValueError):
                self.record(pairs=pairs)
        self.host.return_value = dict(self.desktop, session='locked')
        with self.assertRaises(ValueError):
            self.record()
        self.host.return_value = self.desktop
        for rows in (self.rows * 2, self.rows[:-1], [dict(row, arguments=['cl', '/O2']) for row in self.rows]):
            self.db.write_text(json.dumps(rows))
            with self.assertRaises(ValueError):
                self.record()
        for flag in ('/Od', '-O1', '/MD', '/MTd', '-UNDEBUG', '/D_DEBUG'):
            row = dict(self.rows[0], arguments=[*self.rows[0]['arguments'], flag])
            self.db.write_text(json.dumps([row, *self.rows[1:]]))
            with self.subTest(flag=flag), self.assertRaises(ValueError):
                self.record()
        self.child.assert_not_called()
        self.assertFalse(self.out.exists())

    def test_recheck_inputs_before_publication(self):
        def change(args, **kwargs):
            if self.child.call_count == 12:
                (self.out / 'inputs.json').write_text('{}')
            return self.emit(args, **kwargs)
        self.child.side_effect = change
        with self.assertRaisesRegex(ValueError, 'inputs'):
            self.record()
        self.assertFalse((self.out / 'report.json').exists())

    def test_mismatch_or_failure_never_publishes(self):
        for case in ('exe', 'desktop', 'exit', 'timeout', 'renderer', 'observer', 'retirement'):
            def change(args, **kwargs):
                if case == 'timeout':
                    raise subprocess.TimeoutExpired(args, 240)
                if case == 'exe':
                    self.exe.write_bytes(b'changed')
                if case == 'desktop':
                    self.host.return_value = dict(self.desktop, remote=True)
                if case == 'observer':
                    args = [*args[:3], 'observed']
                if case == 'retirement':
                    kwargs['stdout'].write(b'CGPUI: Vulkan shutdown wait failed (-1)\n')
                self.emit(args, **kwargs)
                return subprocess.CompletedProcess(args, 7 if case == 'exit' else 0)
            self.out = self.out.with_name(case)
            self.host.return_value = self.desktop
            self.child.side_effect = change
            self.child.reset_mock()
            with self.subTest(case=case), self.assertRaises((ValueError, subprocess.TimeoutExpired)):
                driver.record(self.exe, self.db, self.out, 'vulkan' if case == 'renderer' else 'dx12')
            self.child.assert_called_once()
            self.assertTrue((self.out / '00-stable.json').exists())
            self.assertFalse((self.out / 'report.json').exists())


if __name__ == '__main__':
    unittest.main()
