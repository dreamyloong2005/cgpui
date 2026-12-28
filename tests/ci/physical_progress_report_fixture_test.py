"""Synthetic external annotation files test the reviewer, not a keyboard or panel."""
from contextlib import redirect_stderr, redirect_stdout
from hashlib import sha256
from io import StringIO
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import physical_progress_report as cli


def action(**changes):
    return {'focused': True, 'before': 25, 'after': 75} | changes


def native(system='win32', backend='dx12', frames=3):
    return ''.join(f'progress-optical-v1\t{stage}\tone\t{system}\t{backend}\t0\t1500\t{count}\t'
                   'physical=unverified\tfixture\r\n' for stage, count in [('begin', 1), ('end', frames)]).encode()


def trace(*trials):
    text = 'trial,tick,key,bar\r\n'
    for n in trials:
        for i in range(6):
            text += f'{n},{n*10+i},{"down" if i == 2 else "up"},{"blue" if i < 4 else "green"}\r\n'
    return text.encode()


class ProgressReport(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory()))
        self.enterContext(redirect_stderr(StringIO()))
        self.enterContext(redirect_stdout(StringIO()))
        self.enterContext(patch('subprocess.Popen', side_effect=AssertionError('offline only')))
        self.output = self.root / 'new report.json'
        self.header = self.root / 'session.json'
        self.data = dict(trace=trace(1), capture=b'synthetic recording', build=b'not executable')
        self.data['native'] = native()
        common = dict(schema=1, source='high_speed_camera', instrument='fixture', clock_id='one')
        self.clock = dict(**common, sample_hz=1000, clock_error_ppm=0, skew_us=10,
                          reference='test reference', method='synthetic')
        self.group = dict(**common, system='win32', backend='dx12', software=False, adapter='fixture',
                          driver='test', panel='fixture panel', keyboard='fixture keyboard',
                          input='physical_right_arrow', panel_px=[2560, 1600], refresh_millihz=240000,
                          bar_px=[100, 50, 150, 30], sample_px=[190, 65], window_ticks=3, actions=[action()])

    def prepare(self):
        self.data['calibration'] = json.dumps(self.clock).encode()
        self.args = [str(self.header), '--output', str(self.output)]
        self.group['sha256'] = {}
        for name, body in self.data.items():
            path = self.root / name
            path.write_bytes(body)
            self.args += ['--' + name, str(path)]
            self.group['sha256'][name] = sha256(body).hexdigest()
        self.header.write_text(json.dumps(self.group), encoding='utf8')

    def invalid(self):
        self.assertEqual(cli.main(self.args), 2)
        self.assertFalse(self.output.exists())

    def test_review_is_not_physical_signoff_and_never_overwrites(self):
        self.prepare()
        self.assertEqual(cli.main(self.args + ['--require-50']), 1)
        raw = self.output.read_bytes()
        report = json.loads(raw)
        self.assertEqual(report['physical'], 'unverified')
        self.assertIsNone(report['percentiles_us'])
        self.assertEqual(report['trials'][0]['latency_us'], dict(estimate_us=2000, lower_us=990, upper_us=3010))
        self.assertEqual(report['session_sha256'], sha256(self.header.read_bytes()).hexdigest())
        self.assertNotIn(str(self.root), raw.decode())
        self.assertEqual(cli.main(self.args), 2)
        self.assertEqual(self.output.read_bytes(), raw)

    def test_only_verified_actions_contribute(self):
        self.group['actions'] = [action(), action(before=0), action(after=None), action(after=100),
                                 action(focused=False), action(), action()]
        self.data['trace'] = trace(1, 2, 3, 4, 5, 7).replace(b'7,74,up,green', b'7,74,up,blue').replace(
            b'7,75,up,green', b'7,75,up,blue')
        self.prepare()
        self.assertEqual(cli.main(self.args), 1)
        report = json.loads(self.output.read_bytes())
        self.assertEqual([report[k] for k in ('attempted', 'observed', 'failed', 'dropped')], [7, 1, 2, 4])
        self.assertEqual([r['reason'] for r in report['trials']], ['blue_to_green', 'unverified_start',
                         'unreadable_result', 'wrong_value', 'unverified_start', 'missing_trial', 'no_response'])
        self.assertTrue(all(r['latency_us'] is None for r in report['trials'][1:]))

    def test_single_group_percentiles(self):
        self.group.update(source='synchronized_sensor', system='cocoa', backend='metal', actions=[action()] * 50)
        self.clock.update(source='synchronized_sensor')
        self.data['trace'] = trace(*range(1, 51))
        self.data['native'] = native('cocoa', 'metal', 101)
        self.prepare()
        self.assertEqual(cli.main(self.args + ['--require-50']), 0)
        report = json.loads(self.output.read_bytes())
        self.assertEqual(report['percentiles_us']['p95']['estimate_us'], 2000)
        self.assertEqual(report['physical'], 'unverified')
        self.assertEqual(report['native'], dict(frames=101, scale_milli=1500))

    def test_native_session_and_scale_must_match(self):
        for raw in (native('win32', 'vulkan'), native('x11', 'vulkan'), native(frames=1),
                    native().replace(b'one', b'other'), native().replace(b'\t0\t', b'\t1\t'),
                    native().replace(b'fixture', b'other'), native().replace(b'1500', b'1000'),
                    native()[:-1], native() + native(), native().splitlines(keepends=True)[0]):
            self.data['native'] = raw
            self.prepare()
            self.invalid()

    def test_native_limits_apply_even_when_the_panel_geometry_matches(self):
        for scale, frames, valid in [(99, 3, False), (100, 3, True), (32000, 2**31 - 1, True),
                                     (32001, 3, False), (1500, 2**31, False)]:
            with self.subTest(scale=scale, frames=frames):
                self.data['native'] = native(frames=frames).replace(b'1500', str(scale).encode())
                w, h = round(scale / 10), round(scale / 50)
                self.group.update(panel_px=[4096, 2160], bar_px=[100, 50, w, h],
                                  sample_px=[100 + round(0.6 * w), 50 + h // 2])
                self.output = self.root / f'review-{scale}-{frames}.json'
                self.prepare()
                self.assertEqual(cli.main(self.args), 0 if valid else 2)
                self.assertEqual(self.output.exists(), valid)

    def test_wrong_ui_value_is_not_masked_by_truncation(self):
        self.group['actions'] = [action(after=100)]
        self.data['trace'] = b''.join(trace(1).splitlines(keepends=True)[:4])
        self.prepare()
        self.assertEqual(cli.main(self.args), 1)
        trial, = json.loads(self.output.read_bytes())['trials']
        self.assertEqual((trial['status'], trial['reason']), ('failed', 'wrong_value'))
        self.assertEqual(trial['optical']['reason'], 'window_truncated')

    def test_no_missing_or_changed_artifacts(self):
        self.prepare()
        for name in self.data:
            with self.subTest(name=name):
                (self.root / name).write_bytes(b'changed')
                self.invalid()
                self.prepare()
        self.header.write_text('{"schema":1,' + self.header.read_text()[1:], encoding='utf8')
        self.invalid()
        (self.root / 'calibration').unlink()
        self.invalid()

    def test_provenance_and_mapping(self):
        for field, value in [('software', True), ('software', 0), ('source', 'screenshot'),
                             ('input', 'TestContext'), ('backend', 'metal'), ('panel', ''),
                             ('sample_px', [120, 65]), ('bar_px', [2550, 50, 150, 30]),
                             ('actions', [action(focused=1)]), ('window_ticks', True)]:
            with self.subTest(field=field), patch.dict(self.group, {field: value}):
                self.prepare()
                self.invalid()
        for field, value in [('clock_id', 'other'), ('instrument', 'other'), ('reference', ''),
                             ('sample_hz', False), ('clock_error_ppm', -1), ('skew_us', 1.5)]:
            with self.subTest(field=field), patch.dict(self.clock, {field: value}):
                self.prepare()
                self.invalid()

    def test_no_tick_reuse_reordering_or_truncation(self):
        self.group['actions'] *= 2
        for body in (trace(1, 1), trace(2, 1), trace(1, 3), trace(1)[:-1],
                     trace(1, 2).replace(b'2,20', b'2,15'), trace(1).replace(b'blue', b'guess')):
            self.data['trace'] = body
            self.prepare()
            self.invalid()


if __name__ == '__main__':
    unittest.main()
