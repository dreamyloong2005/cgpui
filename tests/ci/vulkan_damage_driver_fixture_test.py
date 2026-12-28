"""Run the P6 recorder against synthetic child logs, never launch a window."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
from unittest import mock
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.dev import measure_vulkan_damage as driver
from vulkan_damage_plain_fixture_test import fixture as plain_fixture
from vulkan_damage_samples_fixture_test import VERIFIED, fixture


class DamageCampaign(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.logs = dict(verify=VERIFIED, full=fixture('full'), partial=fixture('partial'))

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        self.output, self.exe, self.db = root / 'new', root / 'fake.exe', root / 'compile_commands.json'
        self.exe.write_bytes(b'not executable')
        self.rows = [dict(file='src/' + name + '.cpp', arguments=['cl', '/O2']) for name in
                     ('vulkan_damage_probe', 'vulkan_damage_workload_test_support',
                      'vulkan_damage_history', 'vulkan_presentation')]
        self.db.write_text(json.dumps(self.rows))
        self.desktop = dict(ac_line=1, session='unlocked', remote=False, power_scheme='test',
                            screen=dict(width=1280, height=720, dpi=144, refresh_hz=120, monitors=1))
        self.host = self.enterContext(mock.patch.object(driver.host, 'sample', return_value=self.desktop))
        self.enterContext(mock.patch.object(driver.host, 'environment', return_value={}))
        self.child = self.enterContext(mock.patch.object(driver.subprocess, 'run', side_effect=self.emit))

    def emit(self, args, *, stdout, env, **kwargs):
        self.assertNotIn('CGPUI_VULKAN_PARTIAL_REDRAW', env)
        self.assertEqual(env['CGPUI_RENDERER'], 'vulkan')
        stdout.write(self.logs[args[1]].encode())
        return subprocess.CompletedProcess(args, 0)

    def record(self, pairs=6):
        return driver.record(self.exe, self.db, self.output, pairs)

    def include_plain(self):
        self.rows.extend(dict(file=name + '.cpp', arguments=['cl', '/O2']) for name in
                         ('vulkan_damage_plain_test_support', 'vulkan_damage_verify_test_support',
                          'vulkan_frame_diagnostic_resources'))
        self.db.write_text(json.dumps(self.rows))
        self.logs = {**self.logs, **{m: plain_fixture(m) for m in ('plain-full', 'plain-partial')}}


class DamageDriver(DamageCampaign):
    def test_abba_and_provenance(self):
        with mock.patch.dict(driver.os.environ, CGPUI_VULKAN_PARTIAL_REDRAW='1'):
            self.record()
        report = json.loads((self.output / 'report.json').read_bytes())
        order = ['verify', *driver.ABBA * 3]
        self.assertEqual([call.args[0][1] for call in self.child.call_args_list], order)
        self.assertEqual(report['inputs']['order'], order)
        self.assertEqual(report['summary']['paired']['pairs'], 6)
        for receipt in report['evidence']:
            raw = self.output / receipt['raw']['name']
            self.assertEqual(receipt['raw'], driver.identity(raw))
            self.assertEqual(receipt, json.loads(raw.with_suffix('.json').read_bytes()))
        with self.assertRaises(FileExistsError):
            self.record()

    def test_plain_timing_requires_its_own_inputs_and_pixel_check(self):
        def record():
            return driver.record(self.exe, self.db, self.output, 6, untraced=True)
        with self.assertRaisesRegex(ValueError, 'vulkan_damage_plain_test_support'):
            record()
        self.child.assert_not_called()
        self.include_plain()
        summary = record()
        report = json.loads((self.output / 'report.json').read_bytes())
        self.assertEqual(summary, report['summary'])
        self.assertEqual(report['inputs']['timing'], 'plain')
        order = ['verify', *['plain-full', 'plain-partial', 'plain-partial', 'plain-full'] * 3]
        self.assertEqual(report['inputs']['order'], order)
        self.assertEqual([call.args[0][1] for call in self.child.call_args_list], order)
        self.assertEqual(summary['paired']['pairs'], 6)
        self.assertNotIn('gpu_p50_ns', summary['paired']['metrics'])
        self.assertNotIn('area_ratio', summary['paired']['metrics'])
        self.assertEqual(summary['modes']['plain-partial']['reduced_frames']['median'], 1199)

    def test_unsafe_admission_and_missing_compiler_evidence(self):
        for change in (dict(ac_line=0), dict(ac_line=True), dict(session='locked'), dict(remote=True),
                       dict(remote=0), dict(power_scheme=None), dict(screen=dict(self.desktop['screen'], dpi=True)),
                       dict(screen=dict(self.desktop['screen'], refresh_hz=1))):
            self.host.return_value = dict(self.desktop, **change)
            with self.assertRaises(ValueError):
                self.record()
        self.host.return_value = self.desktop
        for pairs in (0, 4, 7, 32):
            with self.assertRaises(ValueError):
                self.record(pairs)
        for rows in (self.rows[:-1], self.rows * 2):
            self.db.write_text(json.dumps(rows))
            with self.assertRaises(ValueError):
                self.record()
        self.child.assert_not_called()

    def test_failure_preserves_logs_and_skips_timing(self):
        def fail(args, **kwargs):
            self.emit(args, **kwargs)
            return subprocess.CompletedProcess(args, 7)
        self.child.side_effect = fail
        with self.assertRaisesRegex(ValueError, 'exit 7'):
            self.record()
        self.assertEqual(self.child.call_count, 1)
        self.assertEqual((self.output / '00-verify.log').read_text(), VERIFIED)
        self.assertFalse((self.output / 'report.json').exists())

    def test_timeout_cannot_be_evidence(self):
        self.child.side_effect = subprocess.TimeoutExpired('fake', 240)
        with self.assertRaises(subprocess.TimeoutExpired):
            self.record()
        self.assertEqual(json.loads((self.output / '00-verify.json').read_bytes())['timeout_seconds'], 240)
        self.assertFalse((self.output / 'report.json').exists())

    def test_desktop_changes_during_verification(self):
        self.host.side_effect = [self.desktop, self.desktop, dict(self.desktop, session='locked')]
        with self.assertRaisesRegex(ValueError, 'changed'):
            self.record()
        self.assertEqual(self.child.call_count, 1)

    def test_binary_changes_mid_pair(self):
        def changed(args, **kwargs):
            if args[1] == 'partial':
                self.exe.write_bytes(b'different')
            return self.emit(args, **kwargs)
        self.child.side_effect = changed
        with self.assertRaisesRegex(ValueError, 'changed'):
            self.record()
        self.assertEqual(self.child.call_count, 3)
        self.assertFalse((self.output / 'report.json').exists())

    def test_verify_receipt_rechecked_before_publication(self):
        def changed(args, **kwargs):
            if args[1] == 'full':
                path = self.output / '00-verify.json'
                path.write_text(json.dumps(dict(json.loads(path.read_bytes()), exit=False)))
            return self.emit(args, **kwargs)
        self.child.side_effect = changed
        with self.assertRaisesRegex(ValueError, '00-verify'):
            self.record()
        self.assertFalse((self.output / 'report.json').exists())


if __name__ == '__main__':
    unittest.main()
