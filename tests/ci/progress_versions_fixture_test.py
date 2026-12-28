"""Capture and replay synthetic progress-v1 programs without a desktop."""
from contextlib import contextmanager, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.dev import measure_progress_versions as driver
from progress_pairs_fixture_test import fixture


class ProgressVersions(unittest.TestCase):
    def setUp(self):
        temp = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.inputs = []
        self.rows = [dict(file='D:/examples/component_lab/' + s, arguments=['cl', '/MT', '/DNDEBUG', '/O2'])
                     for s in driver.evidence.UNITS]
        for role in ('baseline', 'candidate'):
            root = temp / role
            root.mkdir()
            exe, db = root / 'lab_progress_probe.exe', root / 'commands.json'
            exe.write_bytes(role.encode())
            db.write_text(json.dumps(self.rows))
            self.inputs.extend((exe, db))
        self.out = temp / 'capture'
        self.desktop = dict(ac_line=1, session='unlocked', remote=False, power_scheme='ac',
                            screen=dict(width=1280, height=720, dpi=120, refresh_hz=60, monitors=1))
        host = driver.evidence.host
        config = dict(os='Windows', processor='', machine='x64', settings=dict.fromkeys(host.SETTINGS))
        self.desktop_query = self.enterContext(mock.patch.object(host, 'sample', return_value=self.desktop))
        self.settings = self.enterContext(mock.patch.object(host, 'environment', return_value=config))
        self.held = False
        self.lease = self.enterContext(mock.patch.object(driver, 'exclusive', side_effect=self.exclusive))
        self.child = self.enterContext(mock.patch.object(driver.subprocess, 'run', side_effect=self.launch))
        self.enterContext(mock.patch.dict(driver.os.environ, CGPUI_DX12_ADAPTER='warp'))
        self.enterContext(redirect_stdout(StringIO()))
        self.raw = fixture()
        self.edit = lambda role, err: self.raw

    @contextmanager
    def exclusive(self):
        self.held = True
        try:
            yield
        finally:
            self.held = False

    def launch(self, args, *, env, cwd, stdout, stderr, stdin, timeout):
        self.assertTrue(self.held)
        self.assertEqual(cwd, Path(args[0]).parent)
        self.assertEqual(args[1:], ['120', '1200'])
        self.assertEqual(env['CGPUI_RENDERER'], 'dx12')
        self.assertNotIn('CGPUI_DX12_ADAPTER', env)
        self.assertEqual((stdin, timeout), (subprocess.DEVNULL, 240))
        stdout.write(self.edit(cwd.name, stderr))
        return subprocess.CompletedProcess(args, 0)

    def measure(self, **kwargs):
        return driver.measure(*self.inputs, self.out, 'dx12', **kwargs)

    def test_lease_order_and_offline_replay(self):
        result = self.measure()
        self.lease.assert_called_once()
        self.assertFalse(self.held)
        self.assertEqual([c.kwargs['cwd'].name for c in self.child.call_args_list],
                         ['baseline', 'candidate', 'candidate', 'baseline'] * 3)
        self.assertEqual(result['metrics']['all']['new_calls_total']['equal'], 6)
        with self.assertRaises(FileExistsError):
            self.measure()
        for mock_call in (self.lease, self.desktop_query, self.settings, self.child):
            mock_call.side_effect = AssertionError()
        self.assertEqual(result, self.measure(verify=True))
        for name, data in (('report.json', b'{}'), ('00-baseline.json', b'{}'),
                           ('01-candidate.err', b'warning'), ('02-candidate.log', b'partial')):
            path = self.out / name
            saved = path.read_bytes()
            path.write_bytes(data)
            with self.subTest(name=name), self.assertRaises(ValueError):
                self.measure(verify=True)
            path.write_bytes(saved)
        self.inputs[2].write_bytes(b'new build')
        with self.assertRaises(ValueError):
            self.measure(verify=True)

    def test_invalid_inputs_do_not_launch(self):
        self.lease.side_effect = ValueError('busy')
        with self.assertRaises(ValueError):
            self.measure()
        self.lease.side_effect = self.exclusive
        for rows in ([], self.rows * 2, self.rows[1:],
                     [dict(r, arguments=r['arguments'] + ['/Od']) for r in self.rows]):
            self.inputs[1].write_text(json.dumps(rows))
            with self.assertRaises(ValueError):
                self.measure()
        self.inputs[1].write_bytes(self.inputs[3].read_bytes())
        self.inputs[0].write_bytes(self.inputs[2].read_bytes())
        with self.assertRaises(ValueError):
            self.measure()
        self.child.assert_not_called()
        self.assertFalse(self.out.exists())

    def test_drift_or_failure_invalidates_campaign(self):
        def moved(err):
            self.desktop_query.return_value = dict(self.desktop, session='locked')
            return self.raw

        def replaced(err):
            self.inputs[0].write_bytes(b'changed while B ran')
            return self.raw

        def warning(err):
            err.write(b'CGPUI: Vulkan shutdown wait failed')
            return self.raw

        for edit in (warning, lambda err: self.raw.replace(b'Test adapter', b'Other'), moved, replaced):
            self.out = self.out.with_name(self.out.name + 'x')
            self.desktop_query.return_value = self.desktop
            self.edit = lambda role, err: self.raw if role == 'baseline' else edit(err)
            self.child.reset_mock()
            with self.assertRaises(ValueError):
                self.measure()
            self.assertEqual(self.child.call_count, 2)
            self.assertFalse(self.held or (self.out / 'report.json').exists())


if __name__ == '__main__':
    unittest.main()
