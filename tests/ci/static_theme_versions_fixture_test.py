"""Two synthetic binaries, mocked launches. Never records native performance evidence."""
import json
from pathlib import Path
import subprocess
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.dev import measure_static_theme_versions as versions
import static_theme_driver_fixture_test as fixture
from static_theme_version_samples_fixture_test import version_fixture


class VersionCapture(unittest.TestCase):
    def setUp(self):
        fixture.ThemeLaunch.setUp(self)
        self.other = self.exe.with_name('candidate.exe')
        self.other.write_bytes(b'new')
        self.db2 = self.db.with_name('other.json')
        self.db2.write_bytes(self.db.read_bytes() + b' ')
        self.environment = versions.driver.host.environment
        self.settings = dict.fromkeys(versions.driver.host.SETTINGS)
        self.config = dict(os='fixture', machine='machine', processor='', settings=self.settings)
        self.environment.return_value = self.config
        self.edit = lambda text: text

    def emit(self, args, *, env, stdout, timeout, stderr):
        self.assertEqual(timeout, 240)
        self.assertEqual(stderr, subprocess.STDOUT)
        self.assertNotIn('CGPUI_VULKAN_PARTIAL_REDRAW', env)
        self.assertEqual(args[1], env['CGPUI_RENDERER'])
        text = version_fixture(args[2], int(args[3] == 'observed')).replace('backend=dx12', 'backend=' + args[1])
        if Path(args[0]) == self.other:
            text = text.replace('attempts=1', 'attempts=2')
        stdout.write(self.edit(text).encode())
        return subprocess.CompletedProcess(args, 0)

    def measure(self, **kwargs):
        return versions.measure(self.exe, self.db, self.other, self.db2, self.out, 'vulkan', **kwargs)

    def test_interleaved_launches_and_offline_replay(self):
        summary = self.measure(observed=True)
        a, b = str(self.exe), str(self.other)
        order = [(a, 'stable'), (b, 'stable'), (a, 'alternate'), (b, 'alternate'),
                 (b, 'alternate'), (a, 'alternate'), (b, 'stable'), (a, 'stable')] * 3
        self.assertEqual([c.args[0] for c in self.child.call_args_list],
                         [[exe, 'vulkan', mode, 'observed'] for exe, mode in order])
        self.assertEqual(summary['modes']['stable']['attempts']['one']['matched_pairs'], 0)
        with self.assertRaises(FileExistsError):
            self.measure(observed=True)
        self.child.side_effect = self.host.side_effect = self.environment.side_effect = AssertionError()
        self.assertEqual(self.measure(observed=True, verify=True), summary)
        for options in (dict(observed=False), dict(observed=True, pairs=8)):
            with self.assertRaises(ValueError):
                self.measure(verify=True, **options)
        with self.assertRaises(ValueError):
            versions.measure(self.other, self.db2, self.exe, self.db, self.out, 'vulkan', observed=True, verify=True)

    def test_replay_recalculates_instead_of_trusting_report(self):
        self.measure()
        report = self.out / 'report.json'
        original = json.loads(report.read_bytes())
        for file, data in (('report.json', dict(original, summary={})),
                           ('inputs.json', dict(original['inputs'], order=[])),
                           ('00-baseline-stable.json', dict(original['evidence'][0], exit=False))):
            path = self.out / file
            saved = path.read_bytes()
            path.write_text(json.dumps(data))
            with self.subTest(file=file), self.assertRaises(ValueError):
                self.measure(verify=True)
            path.write_bytes(saved)
        (self.out / '01-candidate-stable.log').write_bytes((self.out / '00-baseline-stable.log').read_bytes())
        with self.assertRaises(ValueError):
            self.measure(verify=True)
        self.assertEqual(self.child.call_count, 24)

    def test_admission_before_launch(self):
        for data in (b'', self.exe.read_bytes()):
            self.other.write_bytes(data)
            with self.assertRaisesRegex(ValueError, 'binaries'):
                self.measure()
        self.other.write_bytes(b'other')
        self.db2.write_text('[]')
        with self.assertRaisesRegex(ValueError, 'Release'):
            self.measure()
        self.child.assert_not_called()
        self.assertFalse(self.out.exists())

    def test_incomplete_campaign_retains_evidence_but_never_publishes(self):
        for case in ('software', 'device', 'work', 'other', 'db', 'env', 'timeout', 'input'):
            def change(text):
                if case == 'timeout':
                    raise subprocess.TimeoutExpired('test', 240)
                if case == 'other':
                    self.other.write_bytes(b'changed')
                if case == 'db':
                    self.db2.write_bytes(self.db2.read_bytes() + b' ')
                if case == 'env':
                    self.environment.return_value = dict(self.config, os='drift')
                if case == 'input' and self.child.call_count == 24:
                    (self.out / '00-baseline-stable.log').write_bytes(b'')
                if case == 'device' and self.child.call_count == 2:
                    return text.replace('luid=123', 'luid=456')
                if case == 'work':
                    return text.replace('commands=1001', 'commands=1000', 1)
                return text.replace('software=0', 'software=1') if case == 'software' else text
            self.out = self.out.with_name(case)
            self.environment.return_value = self.config
            self.edit = change
            self.child.reset_mock()
            with self.subTest(case=case), self.assertRaises((ValueError, subprocess.TimeoutExpired)):
                self.measure()
            self.assertEqual(self.child.call_count, {'device': 2, 'input': 24}.get(case, 1))
            self.assertTrue((self.out / '00-baseline-stable.json').is_file())
            self.assertFalse((self.out / 'report.json').exists())


if __name__ == '__main__':
    unittest.main()
