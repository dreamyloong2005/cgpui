"""Synthetic schema 3 Dock observations; never open a native window."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from dock_manual_report_fixture_test import dock, log, state, trace, window


def live(display='normal', pending=None, key=1, runtime=11):
    return dict(window(key, runtime), display_state=display, placement=pending)


def report(*snapshots, **options):
    rows = trace(*snapshots, snapshots[-1], schema=3, **options)
    return dock.summarize(log(rows).splitlines())


class DockManualPlacement(unittest.TestCase):
    def test_adjacent_live_pairs_and_repeated_end(self):
        a = state(windows=[live(), live('fullscreen', 'fit', 2, 22)])
        b = state(windows=[live(key=2, runtime=22), live('minimized', 'restore')], panel_window=2)
        c = state(windows=[live('maximized', 'fit'), live('fullscreen', None, 2, 22)])
        d = state(windows=[live(), live('normal', 'restore', 2, 22)])
        result = report(a, b, c, d)
        self.assertEqual(result['samples'], 4)
        self.assertEqual(result['panel_window_changes'], 2)
        self.assertEqual(result['placement'], dict(
            active_window_samples=8, unknown_state_samples=0, fit_samples=2, restore_samples=2,
            non_normal_to_normal=3, pending_appeared=2, pending_cleared=2,
            normal_return_with_clear=2, pending_final=1))
        self.assertTrue(all(type(x) is int for x in result['placement'].values()))

    def test_missing_inactive_or_replaced_windows_break_continuity(self):
        start = state(windows=[live('minimized', 'restore')])
        off = dict(live(None), active=False, scale=None, presented=False)
        for gap in ([], [off], [live(key=2)], [live(runtime=22)]):
            with self.subTest(windows=gap):
                counts = report(start, state(windows=gap), state(windows=[live('normal', 'fit')]))['placement']
                for key in ('pending_appeared', 'pending_cleared', 'non_normal_to_normal',
                            'normal_return_with_clear', 'unknown_state_samples'):
                    self.assertEqual(counts[key], 0, key)
                self.assertEqual(counts['pending_final'], 1)

    def test_unknown_is_not_a_normal_state_or_a_return(self):
        snapshots = [state(windows=[w]) for w in (live('maximized', 'fit'), live(None), live())]
        counts = report(*snapshots)['placement']
        self.assertEqual(counts['unknown_state_samples'], 1)
        self.assertEqual(counts['pending_cleared'], 1)
        self.assertEqual(counts['non_normal_to_normal'], 0)
        self.assertEqual(counts['normal_return_with_clear'], 0)
        result = report(state(windows=[live(None)]), system='wayland', backend='vulkan', mode='check')
        self.assertEqual(result['scope'], 'preflight_only')
        self.assertEqual(result['placement']['unknown_state_samples'], 1)
        self.assertEqual(result['placement']['active_window_samples'], 1)

    def test_reject_missing_invalid_and_unsupported_fields(self):
        for key in ('display_state', 'placement'):
            missing = live()
            del missing[key]
            with self.assertRaises(ValueError):
                report(state(windows=[missing]))
            for value in (False, 0, 'unknown', '', [], {}):
                with self.subTest(key=key, value=value), self.assertRaises(ValueError):
                    report(state(windows=[dict(live(), **{key: value})]))
        for w in (live(), live(None, 'restore')):
            with self.assertRaises(ValueError):
                report(state(windows=[w]), system='wayland', backend='vulkan')
            with self.assertRaises(ValueError):
                report(state(windows=[dict(w, active=False, scale=None, presented=False)]))

    def test_legacy_unchanged_but_never_mixed(self):
        old = state()
        result = dock.summarize(log(trace(old, old)).splitlines())
        self.assertNotIn('placement', result)
        self.assertEqual(result['first']['panel_window'], 1)
        self.assertIn('preview', result['final'])
        for fields in (dict(placement=None), dict(display_state=None), dict(display_state='normal', placement='fit')):
            s = state(windows=[dict(window(), **fields)])
            with self.assertRaises(ValueError):
                dock.summarize(log(trace(s, s)).splitlines())
        # Individual rows are each valid, but a schema change cannot be a change sample.
        new = state(windows=[live()])
        mixed = trace(old, new, new)
        for row in mixed[1:]:
            row['schema'] = 3
        with self.assertRaises(ValueError):
            dock.summarize(log(mixed).splitlines())

    def test_cli_redacts_identifiers_and_coordinates(self):
        w = dict(live('fullscreen', 'restore', 87654, 76543), bounds=[12345, 65432, 900, 700])
        s = state(windows=[w], preview=87654, panel_window=87654)
        path = Path(self.enterContext(TemporaryDirectory())) / 'private.txt'
        path.write_text(log(trace(s, s, schema=3)), encoding='utf-8-sig')
        with redirect_stdout(StringIO()) as out, redirect_stderr(StringIO()) as err:
            self.assertEqual(dock.main([str(path)]), 0)
        self.assertFalse(err.getvalue())
        self.assertNotRegex(out.getvalue(), '87654|76543|12345|65432|private|ab12|pass|ready')
        result = json.loads(out.getvalue())
        for key in ('first', 'final'):
            self.assertNotIn('panel_window', result[key])
            self.assertNotIn('preview', result[key])
        self.assertEqual(result['physical'], 'unverified')
        self.assertEqual(result['manual_review'], 'pending')
        self.assertEqual(result['scope'], 'observation_only')


if __name__ == '__main__':
    unittest.main()
