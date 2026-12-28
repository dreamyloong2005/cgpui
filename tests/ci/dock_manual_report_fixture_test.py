"""Exercise the offline Dock log reader without launching a display or the app."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import dock_manual_report as dock

LEFT = dict(work=[-1600, 0, 1600, 900], units=1, scale=1)
RIGHT = dict(work=[0, 0, 1280, 720], units=1.5, scale=1.5)


def window(key=1, runtime=11, scale=1, captured=False, platform_capture=None):
    return dict(id=key, runtime=runtime, scale=scale, active=bool(runtime), bounds=None, focused=False,
                captured=captured, platform_capture=platform_capture, dragging=False, presented=scale is not None)


def state(**changes):
    return dict(dict(displays=[LEFT, RIGHT], windows=[window()], layout_valid=True, panel_window=1,
                     undo=False, document_bytes=32, preview=None, generation=0, revision=0, records=1,
                     subscriptions=0, extra='private'), **changes)


def trace(*snapshots, **metadata):
    base = dict(dict(schema=2, run_id='ab12' * 8, system='win32', backend='dx12', software=False,
                     mode='observe', physical='unverified'), **metadata)
    return [dict(base, seq=i, elapsed_ms=7 + i // 2, snapshot=s,
                 phase='start' if i == 0 else 'end' if i == len(snapshots) - 1 else 'change')
            for i, s in enumerate(snapshots)]


def log(rows):
    return '\r\n'.join('dock.manual ' + json.dumps(row) for row in rows)


class DockManualReport(unittest.TestCase):
    def setUp(self):
        self.file = Path(self.enterContext(TemporaryDirectory())) / 'private log.txt'

    def run_log(self, text, code=0):
        if text is not None:
            self.file.write_bytes(text.encode('utf-8-sig'))
        with redirect_stdout(StringIO()) as out, redirect_stderr(StringIO()) as err:
            self.assertEqual(dock.main([str(self.file)]), code)
        self.assertNotIn('private', out.getvalue() + err.getvalue())
        self.assertNotIn('ab12' * 8, out.getvalue() + err.getvalue())
        if code:
            self.assertEqual(out.getvalue(), '')
            self.assertTrue(err.getvalue())
            return
        self.assertFalse(err.getvalue())
        result = json.loads(out.getvalue())
        self.assertEqual(result['schema'], 2)
        self.assertNotIn('run_id', result)
        self.assertEqual((result['physical'], result['manual_review']), ('unverified', 'pending'))
        self.assertNotRegex(out.getvalue().lower(), 'pass|ready')
        self.assertEqual(result['log_records'], result['samples'] + 1)
        return result

    def test_adjacent_observations_not_physical_verdicts(self):
        moved = state(windows=[window(2, 22, 1.5), window(scale=1.5)], panel_window=2, undo=True, records=2)
        data = trace(state(), state(windows=[window(captured=True)], preview=0),
                     state(displays=[RIGHT], windows=[window(scale=1.5)]), moved, moved)
        text = 'unrelated private output\r\n' + log(data) + '\r\nother messages'
        report = self.run_log(text)
        self.assertEqual(report['scope'], 'observation_only')
        self.assertEqual((report['samples'], report['elapsed_ms'], report['max_displays']), (4, 9, 2))
        self.assertTrue(report['heterogeneous_scales'] and report['distinct_work_areas'])
        self.assertTrue(report['mixed_scales_distinct_origins'])
        self.assertEqual(report['display_count_changes'], 2)
        for key in ('display_decreases', 'display_increases', 'display_decreases_from_capture',
                    'capture_releases', 'panel_window_changes', 'same_runtime_scale_changes'):
            self.assertEqual(report[key], 1, key)
        self.assertEqual(report['display_increases_from_capture'], 0)
        self.assertEqual((report['first']['records'], report['final']['records']), (1, 2))
        self.assertTrue(report['final']['undo'])

    def test_missing_samples_are_not_disconnects_or_releases(self):
        unavailable = state(displays=[], windows=[window(1, 0, None)], layout_valid=False, panel_window=0,
                            undo=None, document_bytes=None, records=None, subscriptions=None)
        final = state(displays=[RIGHT], windows=[window(2, 22, 1.5)], panel_window=2)
        data = trace(state(windows=[window(captured=True)]), unavailable, final, final)
        report = self.run_log(log(data))
        self.assertEqual(report['unknown_display_samples'], 1)
        self.assertEqual(report['invalid_layout_samples'], 1)
        for key in ('display_count_changes', 'panel_window_changes', 'capture_releases', 'same_runtime_scale_changes'):
            self.assertEqual(report[key], 0, key)

    def test_capture_loss_and_scale_comparison_require_a_live_matching_runtime(self):
        final = state(displays=[RIGHT], windows=[window(runtime=22, scale=1.5)])
        data = trace(state(displays=[LEFT], windows=[window(captured=True)]),
                     state(displays=[LEFT, dict(RIGHT, scale=1)], windows=[dict(window(scale=None), active=False)]),
                     final, final)
        report = self.run_log(log(data))
        self.assertEqual(report['display_increases_from_capture'], 1)
        self.assertEqual(report['display_decreases_from_capture'], 0)
        self.assertEqual(report['same_runtime_scale_changes'], 0)
        self.assertEqual(report['capture_releases'], 0)
        self.assertFalse(report['heterogeneous_scales'])

    def test_check_is_only_preflight_even_with_distinct_scales(self):
        s = state(displays=[LEFT, dict(LEFT, scale=2)], windows=[dict(window(), bounds=[0, 0, 0, 0])])
        for system, backend in [('x11', 'vulkan'), ('wayland', 'vulkan'), ('win32', 'vulkan'), ('cocoa', 'metal')]:
            data = trace(s, s, system=system, backend=backend, software=True, mode='check')
            report = self.run_log(log(data))
            self.assertEqual(report['scope'], 'preflight_only')
            self.assertEqual((report['log_records'], report['samples']), (2, 1))
            self.assertTrue(report['software'])
            self.assertFalse(report['distinct_work_areas'])
            self.assertFalse(report['mixed_scales_distinct_origins'])
        self.run_log(log(trace(s, state(), state(), mode='check')), 2)

    def test_platform_capture_reports_only_supported_active_windows(self):
        inactive = window(3, 0, None)
        off = window(platform_capture=False)
        for windows, expected in (([], None), ([inactive], None), ([off, inactive], False),
                                  ([off, window(2, 22)], None), ([window(captured=True)], None),
                                  ([off, window(2, 22, platform_capture=False)], False),
                                  ([window(), window(2, 22, captured=True, platform_capture=True)], True)):
            s = state(windows=windows)
            with self.subTest(windows=windows):
                report = self.run_log(log(trace(s, s)))
                for key in ('first', 'final'):
                    self.assertIs(report[key]['platform_captured'], expected)
                self.assertEqual(report['platform_capture_mismatch_samples'], 0)

    def test_platform_capture_compare_owners_count_snapshots_not_windows_or_end(self):
        first = state(windows=[window(platform_capture=False)])
        mismatch = state(windows=[window(captured=True, platform_capture=False),
                                  window(2, 22, platform_capture=True)])
        report = self.run_log(log(trace(first, mismatch, mismatch)))
        self.assertIs(report['first']['platform_captured'], False)
        self.assertIs(report['final']['platform_captured'], True)
        self.assertTrue(report['final']['captured'])
        self.assertEqual(report['platform_capture_mismatch_samples'], 1)
        self.assertEqual(report['capture_releases'], 0)

    def test_reject_spliced_runs_even_with_continuous_sequence_and_time(self):
        start = trace(state(windows=[window(captured=True)]), state())[0]
        reduced = state(displays=[LEFT])
        other = trace(state(), reduced, reduced, run_id='cd34' * 8)
        self.run_log(log([start, *other[1:]]), 2)
        self.run_log(log(trace(state(), state(), schema=1)), 2)
        for value in (None, 123, 'a' * 31, 'a' * 33, 'X' * 32):
            self.run_log(log(trace(state(), state(), run_id=value)), 2)

    def test_incomplete_duplicate_mixed_or_malformed(self):
        first, last = trace(state(), state())
        valid = log([first, last])
        for text in (None, '', 'private', valid[:-1], valid + '\ndock.manual', valid + '\n' + valid,
                     log([first]), log([last]), log(trace(state(), state(), state())),
                     log(trace(state(), state(revision=1))),
                     valid.replace('"run_id": "' + 'ab12' * 8 + '", ', ''),
                     valid.replace('"schema": 2', '"schema": 2, "schema": 2'),
                     valid.replace('"units": 1,', '"units": 1e999,'),
                     valid.replace('"extra": "private"', '"extra": NaN')):
            self.run_log(text, 2)
        for change in (dict(seq=True), dict(seq=0), dict(seq=2), dict(elapsed_ms=6), dict(elapsed_ms=7.0),
                       dict(phase='start'), dict(phase='change'), dict(mode='check'), dict(software=0),
                       dict(software=True), dict(physical='verified'), dict(schema=True), dict(backend='vulkan'),
                       dict(system='x11', backend='vulkan'), dict(run_id='d' * 32), dict(unexpected='private')):
            with self.subTest(change=change):
                self.run_log(log([first, dict(last, **change)]), 2)
        self.run_log(log(trace(state(), state(), system='x11', backend='dx12')), 2)

    def test_snapshot_validation(self):
        for s in ({}, None, state(displays={}), state(displays=[dict(LEFT, work=[0, 0, 1])]),
                  state(displays=[dict(RIGHT, scale=0)]), state(displays=[dict(RIGHT, units=False)]),
                  state(windows=[window(), window(2)]), state(windows=[window(), window(runtime=22)]),
                  state(windows=[window(scale=-1)]), state(windows=[dict(window(), captured=1)]),
                  state(windows=[window(platform_capture=0)]), state(windows=[window(platform_capture=1)]),
                  state(windows=[window(1, 0, None, platform_capture=False)]),
                  state(windows=[dict(window(), bounds=[0, 0, -1, 2])]), state(panel_window=-1),
                  state(layout_valid=0), state(preview=False), state(undo='private'), state(revision=1.0),
                  state(generation=-1), state(records=None), state(subscriptions=True)):
            with self.subTest(snapshot=s):
                self.run_log(log(trace(s, s)), 2)
        for key in ('active', 'dragging', 'document_bytes', 'platform_capture'):
            s = state()
            del (s if key == 'document_bytes' else s['windows'][0])[key]
            self.run_log(log(trace(s, s)), 2)


if __name__ == '__main__':
    unittest.main()
