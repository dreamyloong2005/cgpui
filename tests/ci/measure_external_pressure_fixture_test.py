"""Exercise the serial S6 launcher using synthetic stdout and exit status only."""
from contextlib import redirect_stderr, redirect_stdout
import io
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from external_pressure_samples_fixture_test import fixture
from scripts.dev import measure_external_pressure as driver


class PressureDriver(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.probe = Path(temp.name) / 'probe'
        self.probe.write_bytes(b'fake')
        self.output = Path(temp.name) / 'runs'
        self.calls = []
        self.failure = None

    def launch(self, command, *, env, stdout, stderr, timeout):
        path, backend, mode, *options = command
        self.assertEqual(Path(path), self.probe.resolve())
        self.assertEqual(env['CGPUI_RENDERER'], backend)
        self.assertEqual(stderr, subprocess.STDOUT)
        self.assertEqual(timeout, 180)
        surface = 'win32' if sys.platform == 'win32' else env['CGPUI_LINUX_BACKEND']
        self.calls.append((mode, options))
        log = fixture(backend, surface, mode, int(bool(options)))
        stdout.write((log[:200] if self.failure == 'truncated' else log).encode())
        if self.failure == 'timeout':
            raise subprocess.TimeoutExpired(command, timeout)
        if self.failure == 'binary':
            self.probe.write_bytes(b'changed')
        return subprocess.CompletedProcess(command, 7 if self.failure == 'exit' else 0)

    def invoke(self, mode='inline', *options, surface='win32', backend='vulkan', sessions=None):
        argv = [str(self.probe), backend, surface, mode, str(self.output), *options]
        with patch.object(sys, 'platform', 'win32' if surface == 'win32' else 'linux'), \
                patch.object(driver.platform, 'platform', return_value='fixture'), \
                patch.object(driver, 'desktop', side_effect=sessions, return_value=None), \
                patch.object(driver.subprocess, 'run', side_effect=self.launch), \
                redirect_stdout(io.StringIO()), redirect_stderr(io.StringIO()):
            return driver.main(argv)

    def read(self, name):
        return json.loads((self.output / name).read_text(encoding='utf-8'))

    def test_order_and_evidence(self):
        self.assertEqual(self.invoke('pairs', '--runs', '2', backend='dx12'), 0)
        order = ['inline', 'queue', 'queue', 'inline']
        self.assertEqual(self.calls, [(mode, []) for mode in order])
        header = self.read('inputs.json')
        self.assertEqual(header['order'], order)
        self.assertEqual(header['binary'], driver.identity(self.probe))
        report = self.read('report.json')
        self.assertEqual(report['inputs'], header)
        self.assertEqual(report['summary']['paired']['pairs'], 2)
        self.assertEqual(report['summary']['paired']['modes'], ['inline', 'queue'])
        replay = []
        for i, mode in enumerate(order, 1):
            stem = f'{i:02}-{mode}'
            record = self.read(stem + '.json')
            self.assertEqual(record['exit'], 0)
            self.assertEqual(record['raw'], driver.identity(self.output / (stem + '.log')))
            log = (self.output / (stem + '.log')).read_text(encoding='utf-8')
            replay.append(driver.parse(log, header['backend'], header['surface'], mode))
        self.assertEqual(driver.summarize(replay), report['summary'])
        self.assertEqual(self.invoke(), 1)
        self.assertEqual(len(self.calls), 4)
        self.assertEqual(self.read('report.json'), report)

    def test_dx12_reuse_single_and_pairs(self):
        self.assertEqual(self.invoke('reuse', backend='dx12'), 0)
        self.assertEqual(self.calls, [('reuse', [])])
        self.assertIsNone(self.read('report.json')['summary']['paired'])
        self.output = self.probe.parent / 'queues'
        self.calls.clear()
        self.assertEqual(self.invoke('queues', '--runs', '4', backend='dx12'), 0)
        order = ['queue', 'reuse', 'reuse', 'queue'] * 2
        self.assertEqual(self.calls, [(mode, []) for mode in order])
        self.assertEqual(self.read('inputs.json')['order'], order)
        paired = self.read('report.json')['summary']['paired']
        self.assertEqual((paired['pairs'], paired['modes']), (4, ['queue', 'reuse']))

    def test_linux_control(self):
        self.assertEqual(self.invoke('inline', '--allow-software', surface='wayland'), 0)
        self.assertEqual(self.calls, [('inline', ['--allow-software'])])
        summary = self.read('report.json')['summary']
        self.assertTrue(summary['software'])
        self.assertIsNone(summary['paired'])

    def test_rejects_invalid_workloads_before_launch(self):
        for args in [('pairs', '--runs', '3'), ('inline', '--runs', '0'), ('queue', '--runs', '101'),
                     ('pairs', '--allow-software'), ('queue', '--allow-software')]:
            with self.subTest(args=args), self.assertRaises(SystemExit):
                self.invoke(*args)
        with self.assertRaises(SystemExit):
            self.invoke('inline', '--allow-software', backend='dx12')
        with self.assertRaises(SystemExit):
            self.invoke('inline', surface='x11', backend='dx12')
        with self.assertRaises(SystemExit):
            self.invoke('queues', '--runs', '3', backend='dx12')
        for mode in ('reuse', 'queues'):
            for backend, surface in (('vulkan', 'win32'), ('vulkan', 'wayland'), ('dx12', 'x11')):
                with self.assertRaises(SystemExit):
                    self.invoke(mode, '--runs', '2', backend=backend, surface=surface)
            with self.assertRaises(SystemExit):
                self.invoke(mode, '--runs', '2', '--allow-software', backend='dx12')
        self.assertEqual(self.calls, [])
        self.assertFalse(self.output.exists())

    def test_failures_preserve_evidence_and_stop(self):
        for failure in ('exit', 'timeout', 'truncated', 'binary', 'session'):
            with self.subTest(failure=failure):
                self.failure = failure
                self.output = self.probe.parent / failure
                self.calls.clear()
                sessions = ['locked', 'locked', 'active'] if failure == 'session' else None
                self.assertEqual(self.invoke('pairs', '--runs', '2', sessions=sessions), 1)
                self.assertEqual(self.calls, [('inline', [])])
                self.assertFalse((self.output / 'report.json').exists())
                record = self.read('01-inline.json')
                self.assertEqual(record['raw'], driver.identity(self.output / '01-inline.log'))
                if failure == 'timeout':
                    self.assertIsNone(record['exit'])
                    self.assertEqual(record['timeout_seconds'], 180)
                else:
                    self.assertEqual(record['exit'], 7 if failure == 'exit' else 0)


if __name__ == '__main__':
    unittest.main()
