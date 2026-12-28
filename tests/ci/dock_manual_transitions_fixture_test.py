"""Synthetic Dock transitions are observations, not physical acceptance."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from dock_manual_placement_fixture_test import live
from dock_manual_report_fixture_test import LEFT, dock, log, state, trace


def sample(*windows, **changes):
    return state(windows=list(windows), **changes)


def scaled(value, **changes):
    return dict(live(), scale=value, presented=value is not None, **changes)


def lines(*snapshots):
    return log(trace(*snapshots, snapshots[-1], schema=3)).splitlines()


def transitions(*snapshots):
    return dock.summarize(lines(*snapshots), transitions=True)['transitions']


SCALE = dict(adjacent_up=0, adjacent_down=0, after_gap_up=0, after_gap_down=0,
             resumed_unchanged=0, open_gaps=0, interrupted_gaps=0)
DECREASES = dict(dragging_with_capture=0, captured_only=0, idle=0, ambiguous=0)
POST_DECREASE = dict(clear_on_decrease=0, clear_later=0, platform_unknown_on_decrease=0,
                     platform_unknown_later=0, interrupted=0, display_count_changed=0, input_changed=0,
                     pending_final=0, captured_samples=0, dragging_samples=0,
                     platform_capture_samples=0, preview_samples=0)
RETURNS = dict(minimized=0, maximized=0, fullscreen=0)
OFF = dict(live(None), active=False, scale=None, presented=False)
INVALID = dict(layout_valid=False, panel_window=0)


class DockManualTransitions(unittest.TestCase):
    def test_scale_directions_repeated_gap_and_open_tail(self):
        frames = [sample(scaled(scale), revision=i)
                  for i, scale in enumerate((None, 1, 1.5, 1, None, None, 2, None, 1, None, 1, 1, None))]
        result = transitions(*frames)
        self.assertEqual(result, dict(scale=dict(SCALE, adjacent_up=1, adjacent_down=1, after_gap_up=1,
                                                after_gap_down=1, resumed_unchanged=1, open_gaps=1),
                                      display_decreases=DECREASES, post_decrease=POST_DECREASE, returns=RETURNS))
        self.assertTrue(all(type(n) is int for group in result.values() for n in group.values()))
        self.assertEqual(transitions(sample(scaled(None)))['scale'], SCALE)

    def test_only_continuous_unpresented_gaps_can_resume(self):
        first, gap, last = sample(live()), sample(scaled(None)), sample(scaled(2))
        for stop in (sample(), sample(OFF), sample(live(key=2)), sample(live(runtime=22)),
                     sample(dict(scaled(None), presented=True)), sample(live(), **INVALID)):
            with self.subTest(stop=stop):
                counts = transitions(first, gap, stop, gap, last)
                self.assertEqual(counts['scale'], dict(SCALE, interrupted_gaps=1))
                self.assertEqual(transitions(first, stop, last)['scale'], SCALE)

    def test_overlapping_gaps_follow_owners_not_list_positions(self):
        other = dict(live(key=2, runtime=22), scale=2)
        paused = dict(other, scale=None, presented=False)
        start, gaps = sample(live(), other), sample(paused, scaled(None))
        self.assertEqual(transitions(start, gaps)['scale'], dict(SCALE, open_gaps=2))
        self.assertEqual(transitions(start, gaps, sample())['scale'], dict(SCALE, interrupted_gaps=2))
        result = transitions(start, gaps, sample(scaled(2), paused), sample(dict(other, scale=1)))
        self.assertEqual(result['scale'], dict(SCALE, after_gap_up=1, after_gap_down=1))

    def test_normal_return_counts_state_not_placement_requests(self):
        result = transitions(sample(live('minimized'), live('fullscreen', 'fit', 2, 22)),
                             sample(live('normal', 'fit', 2, 22), live('normal', 'restore')),
                             sample(live('maximized', 'restore')), sample(live()))
        self.assertEqual(result['returns'], dict(minimized=1, maximized=1, fullscreen=1))
        self.assertTrue(all(type(n) is int for n in result['returns'].values()))
        start, end = sample(live('fullscreen')), sample(live())
        for stop in (sample(), sample(OFF), sample(live(None)), sample(live(key=2)),
                     sample(live(runtime=22)), sample(live(), **INVALID),
                     sample(live('maximized'), **INVALID)):
            with self.subTest(stop=stop):
                self.assertEqual(transitions(start, stop, end)['returns'], RETURNS)

    def test_decreases_classified_once_from_all_previous_active_windows(self):
        second = live(key=2, runtime=22)
        held = dict(second, captured=True)
        drag = dict(held, dragging=True, platform_capture=True)
        after = sample(live(), displays=[LEFT])
        for before, category in (
                (sample(live(), drag), 'dragging_with_capture'),
                (sample(held, live()), 'captured_only'),
                (sample(live(), dict(OFF, id=2, runtime=22)), 'idle'),
                (sample(OFF), 'ambiguous'), (sample(), 'ambiguous'),
                (sample(dict(live(), captured=True), drag), 'ambiguous'),
                (sample(dict(live(), dragging=True), held), 'ambiguous'),
                (sample(dict(live(), dragging=True), drag), 'ambiguous'),
                (sample(dict(live(), dragging=True)), 'ambiguous'),
                (sample(dict(held, platform_capture=False)), 'ambiguous'),
                (sample(dict(live(), platform_capture=True), held), 'ambiguous'),
                (sample(live(), **INVALID), 'ambiguous')):
            with self.subTest(before=before):
                counts = transitions(before, after)['display_decreases']
                self.assertEqual(counts, dict(DECREASES, **{category: 1}))
                self.assertTrue(all(type(n) is int for n in counts.values()))
        self.assertEqual(transitions(sample(drag), dict(after, **INVALID))['display_decreases'],
                         dict(DECREASES, ambiguous=1))
        unknown = sample(live(), displays=[])
        self.assertEqual(transitions(sample(drag), unknown, after, sample(drag))['display_decreases'], DECREASES)

    def cli(self, text, *options, status=0):
        path = Path(self.enterContext(TemporaryDirectory())) / 'private.txt'
        path.write_text(text, encoding='utf-8-sig')
        with redirect_stdout(StringIO()) as out, redirect_stderr(StringIO()) as err:
            self.assertEqual(dock.main([*options, str(path)]), status)
        self.assertNotRegex(out.getvalue() + err.getvalue(), '87654|76543|12345|65432|private|ab12|pass|ready')
        if status:
            self.assertEqual(out.getvalue(), '')
            self.assertTrue(err.getvalue())
            return
        self.assertFalse(err.getvalue())
        return json.loads(out.getvalue())

    def test_opt_in_cli_is_additive_and_redacted(self):
        w = dict(live('fullscreen', 'restore', 87654, 76543), bounds=[12345, 65432, 900, 700])
        start = sample(w, preview=87654, panel_window=87654)
        end = sample(dict(w, display_state='normal', scale=2))
        source = lines(start, end)
        text = '\n'.join(source)
        default = dock.summarize(source)
        self.assertNotIn('transitions', default)
        self.assertEqual(self.cli(text), default)
        result = self.cli(text, '--transitions')
        self.assertEqual(result, dock.summarize(source, transitions=True))
        self.assertEqual(result.pop('transitions'), dict(scale=dict(SCALE, adjacent_up=1),
                         display_decreases=DECREASES, post_decrease=POST_DECREASE, returns=dict(RETURNS, fullscreen=1)))
        self.assertEqual(result, default)
        self.assertEqual((result['scope'], result['physical'], result['manual_review']),
                         ('observation_only', 'unverified', 'pending'))

    def test_check_mode_software_stays_preflight_only(self):
        s = sample(live(None))
        rows = trace(s, s, schema=3, mode='check', system='wayland', backend='vulkan', software=True)
        result = self.cli(log(rows), '--transitions')
        self.assertEqual(result['transitions'], dict(scale=SCALE, display_decreases=DECREASES,
                                                    post_decrease=POST_DECREASE, returns=RETURNS))
        self.assertTrue(result['software'])
        self.assertEqual((result['scope'], result['physical'], result['manual_review']),
                         ('preflight_only', 'unverified', 'pending'))

    def test_reject_legacy_and_spliced_runs_without_partial_output(self):
        legacy = log(trace(state(), state()))
        self.assertNotIn('transitions', dock.summarize(legacy.splitlines()))
        rows = trace(sample(live()), sample(scaled(2)), sample(scaled(2)), schema=3)
        for row in rows[1:]:
            row['run_id'] = 'cd34' * 8
        for text in (legacy, log(rows)):
            with self.assertRaises(ValueError):
                dock.summarize(text.splitlines(), transitions=True)
            self.cli(text, '--transitions', status=2)


if __name__ == '__main__':
    unittest.main()
