"""Same-program reserve opt-in protocol, entirely synthetic child output."""
import json
import subprocess
import unittest

import static_theme_versions_fixture_test as fixture
from scripts.dev import benchmark_evidence as files, measure_static_theme_versions as versions


HEADER = 'theme.reserve bytes=2097152\n'


class ReserveCapture(unittest.TestCase):
    def setUp(self):
        fixture.VersionCapture.setUp(self)
        row = self.rows[0]
        extra = dict(row, file=row['file'].replace('native.cpp', 'reservation.cpp'))
        self.db.write_text(json.dumps([*self.rows, extra]))

    def measure(self, **options):
        return versions.measure(self.exe, self.db, self.exe, self.db, self.out, 'vulkan',
                                reserve=True, **options)

    def emit(self, args, *, stdout, **kwargs):
        text = fixture.version_fixture(args[2], int(args[3] == 'observed'))
        text = text.replace('backend=dx12', 'backend=vulkan')
        if args[4:] == ['reserve']:
            text = HEADER + text.replace('calls=1200 ', 'calls=1170 ')
        stdout.write(self.edit(text).replace('\n', '\r\n').encode())
        return subprocess.CompletedProcess(args, 0)

    def test_balanced_toggle_and_offline_replay(self):
        summary = self.measure()
        order = [('stable', False), ('stable', True), ('alternate', False), ('alternate', True),
                 ('alternate', True), ('alternate', False), ('stable', True), ('stable', False)] * 3
        expected = [[str(self.exe), 'vulkan', mode, 'plain'] + (['reserve'] if enabled else [])
                    for mode, enabled in order]
        self.assertEqual([c.args[0] for c in self.child.call_args_list], expected)
        report = json.loads((self.out / 'report.json').read_bytes())
        self.assertEqual(report['inputs']['reserve_bytes'], 2097152)
        for mode in ('stable', 'alternate'):
            metrics = summary['modes'][mode]['metrics']['all']
            self.assertEqual(metrics['calls_total']['deltas'], [-30] * 6)
        self.child.side_effect = self.host.side_effect = self.environment.side_effect = AssertionError()
        self.assertEqual(self.measure(verify=True), summary)
        with self.assertRaises(ValueError):
            versions.measure(self.exe, self.db, self.exe, self.db, self.out, 'vulkan', verify=True)
        with self.assertRaises(ValueError):
            versions.measure(self.other, self.db, self.exe, self.db, self.out, 'vulkan', reserve=True, verify=True)

    def test_paths_must_match_even_when_hash_and_name_match(self):
        root = self.out.with_name('copy')
        root.mkdir()
        exe, db = root / self.exe.name, root / self.db.name
        exe.write_bytes(self.exe.read_bytes())
        db.write_bytes(self.db.read_bytes())
        for binary, commands in ((exe, self.db), (self.exe, db), (self.other, self.db2)):
            with self.assertRaises(ValueError):
                versions.measure(self.exe, self.db, binary, commands, self.out, 'vulkan', reserve=True)
        self.db.write_text(json.dumps(self.rows))
        with self.assertRaises(ValueError):
            self.measure()
        self.child.assert_not_called()
        self.assertFalse(self.out.exists())

    def test_header_work_and_environment_are_bound_to_each_launch(self):
        def drift(text):
            self.environment.return_value = dict(self.config, os='changed')
            return text

        def binary(text):
            self.exe.write_bytes(b'new bytes during trial')
            return text

        cases = dict(missing=lambda t: t.removeprefix(HEADER),
                     duplicate=lambda t: HEADER + t,
                     late=lambda t: t.removeprefix(HEADER).replace('theme.frame', HEADER + 'theme.frame', 1),
                     bytes=lambda t: t.replace('2097152', '2097151'),
                     retirement=lambda t: t + 'CGPUI: Vulkan shutdown wait failed (-1)\n',
                     work=lambda t: t.replace('draws=1001', 'draws=1000', 1),
                     backend=lambda t: t.replace('backend=vulkan', 'backend=dx12'),
                     drift=drift, binary=binary, baseline=lambda t: HEADER + t)
        for name, edit in cases.items():
            self.out = self.out.with_name(name)
            self.exe.write_bytes(b'fixture')
            self.environment.return_value = self.config
            self.child.reset_mock()
            self.edit = lambda t: edit(t) if t.startswith(HEADER) or name == 'baseline' else t
            with self.subTest(name=name), self.assertRaises(ValueError):
                self.measure(observed=True)
            self.assertEqual(self.child.call_count, 1 if name == 'baseline' else 2)
            self.assertFalse((self.out / 'report.json').exists())
        self.out = self.out.with_name('ordinary')
        self.edit = lambda t: HEADER + t
        with self.assertRaises(ValueError):
            versions.measure(self.exe, self.db, self.other, self.db2, self.out, 'vulkan')
        self.assertNotIn('reserve_bytes', json.loads((self.out / 'inputs.json').read_bytes()))

    def test_offline_rejects_rehashed_candidate_without_marker(self):
        self.measure()
        self.child.side_effect = self.host.side_effect = self.environment.side_effect = AssertionError()
        inputs = self.out / 'inputs.json'
        original = inputs.read_bytes()
        inputs.write_text(json.dumps(dict(json.loads(original), reserve_bytes=0)))
        with self.assertRaises(ValueError):
            self.measure(verify=True)
        inputs.write_bytes(original)
        report = self.out / 'report.json'
        data = json.loads(report.read_bytes())
        entry = data['evidence'][1]
        log = self.out / entry['raw']['name']
        log.write_bytes(log.read_bytes().split(b'\n', 1)[1])
        entry['raw'] = files.identity(log)
        log.with_suffix('.json').write_text(json.dumps(entry))
        report.write_text(json.dumps(data))
        with self.assertRaises(ValueError):
            self.measure(verify=True)


if __name__ == '__main__':
    unittest.main()
