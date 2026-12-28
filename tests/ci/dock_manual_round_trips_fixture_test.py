"""One panel, one floating owner and one run. None of these are device tests."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from dock_manual_placement_fixture_test import live
from dock_manual_report_fixture_test import dock, log, state, trace
from dock_manual_transitions_fixture_test import INVALID, OFF, lines, sample


MAIN = live()
FLOAT = live(key=2, runtime=22)
OTHER = live(key=3, runtime=33)
HELD = dict(captured=True, dragging=True, platform_capture=True)
HOME = sample(MAIN, undo=True)
START = sample(dict(MAIN, **HELD), preview=0, undo=True)
ZERO = dict(departures=0, interrupted=0, floating_final=0, returned=0,
            scale_up=0, scale_down=0, both_directions=0, detach_preview=0, main_preview=0,
            paired_previews=0, both_directions_with_previews=0, undo_throughout=0,
            bytes_changed=0, document_unknown=0, baseline_unavailable=0, baseline_on_return=0,
            baseline_later=0, baseline_interrupted=0, baseline_pending_final=0)
RETURNED = dict(ZERO, departures=1, returned=1, undo_throughout=1, baseline_on_return=1)


def away(scale=1, **changes):
    w = dict(FLOAT, scale=scale, presented=scale is not None)
    return dict(sample(MAIN, w, panel_window=2, undo=True, records=2), **changes)


def trips(*samples):
    return dock.summarize(lines(*samples), round_trips=True)['round_trips']


class DockManualRoundTrips(unittest.TestCase):
    def test_same_visit_both_directions_previews_and_delayed_baseline(self):
        back = away(windows=[dict(FLOAT, **HELD), MAIN], preview=1)
        visit = (START, away(), away(None), away(1.5), away(2), back, dict(HOME, records=2))
        counts = dict(RETURNED, scale_up=1, scale_down=1, both_directions=1, detach_preview=1,
                      main_preview=1, paired_previews=1, both_directions_with_previews=1, baseline_on_return=0)
        self.assertEqual(trips(*visit), dict(counts, baseline_pending_final=1))
        result = dock.summarize(lines(*visit, HOME), transitions=True, round_trips=True)
        self.assertEqual(result.pop('round_trips'), dict(counts, baseline_later=1))
        self.assertEqual(result['capture_releases'], 1)  # Only the main window survived its release.
        self.assertEqual(result, dock.summarize(lines(*visit, HOME), transitions=True))

    def test_no_stitching_directions_across_windows_visits_or_unknown_frames(self):
        across = (HOME, away(), away(2), HOME, away(2), away(), HOME)
        self.assertEqual(trips(*across), dict(ZERO, departures=2, returned=2, scale_up=1, scale_down=1,
                                              undo_throughout=2, baseline_on_return=2))
        broken = away(windows=[MAIN, dict(FLOAT, scale=None)])
        self.assertEqual(trips(HOME, away(), away(2), broken, away(2), away(), HOME),
                         dict(RETURNED, scale_up=1, scale_down=1))
        self.assertEqual(trips(HOME, away(), away(2), broken, away(), HOME), dict(RETURNED, scale_up=1))
        other = away(windows=[dict(MAIN, scale=2), dict(OTHER, scale=3), FLOAT])
        self.assertEqual(trips(HOME, away(), other, away(), HOME), RETURNED)

    def test_missing_inactive_or_replaced_owner_and_generation_interrupt(self):
        self.assertEqual(trips(away(), HOME), ZERO)
        self.assertEqual(trips(HOME, away()), dict(ZERO, departures=1, floating_final=1))
        for gap in (away(**INVALID), away(panel_window=0), away(generation=1), away(windows=[MAIN]),
                    away(windows=[FLOAT]), away(windows=[OFF, FLOAT]), away(windows=[live(runtime=9), FLOAT]),
                    away(windows=[MAIN, dict(FLOAT, runtime=44)]), away(windows=[MAIN, dict(OFF, id=2, runtime=22)]),
                    away(windows=[MAIN, OTHER], panel_window=3)):
            with self.subTest(gap=gap):
                self.assertEqual(trips(HOME, away(), gap, away(2), HOME), dict(ZERO, departures=1, interrupted=1))
        for final in (dict(HOME, generation=1), sample(live(runtime=9)), sample(MAIN, dict(FLOAT, runtime=33))):
            self.assertEqual(trips(HOME, away(), final), dict(ZERO, departures=1, interrupted=1))
        for start in (sample(OFF), sample(live(runtime=9)), sample(MAIN, generation=1), sample(MAIN, **INVALID)):
            self.assertEqual(trips(start, away(), HOME), ZERO)

    def test_previews_require_immediately_preceding_unambiguous_owner_drag(self):
        for src, others in ((MAIN, []), (dict(MAIN, captured=True), []),
                            (dict(MAIN, **HELD), [dict(OTHER, captured=True)]),
                            (dict(MAIN, captured=True, dragging=True, platform_capture=False), []),
                            (MAIN, [dict(OTHER, **HELD)])):
            before = sample(src, *others, preview=0, undo=True)
            after = away(windows=[dict(MAIN, **HELD), FLOAT], preview=1)
            counts = trips(before, after, HOME)
            self.assertEqual((counts['detach_preview'], counts['main_preview'], counts['paired_previews']), (0, 0, 0))
        self.assertEqual(trips(START, HOME, away(), HOME), RETURNED)
        self.assertEqual(trips(dict(START, preview=1), away(), HOME), RETURNED)
        self.assertEqual(trips(START, away(), HOME), dict(RETURNED, detach_preview=1))

    def test_undo_and_document_observations_include_both_endpoints(self):
        for visit in ((dict(HOME, undo=False), away(), HOME), (HOME, away(undo=False), HOME),
                      (HOME, away(), dict(HOME, undo=False))):
            self.assertEqual(trips(*visit), dict(RETURNED, undo_throughout=0))
        unknown = away(undo=None, document_bytes=None)
        self.assertEqual(trips(HOME, unknown, HOME), dict(RETURNED, undo_throughout=0, document_unknown=1))
        self.assertEqual(trips(HOME, away(document_bytes=37), HOME), dict(RETURNED, bytes_changed=1))

    def test_baseline_requires_same_single_root_and_both_diagnostic_counts(self):
        for before in (dict(HOME, records=None, subscriptions=None), dict(HOME, records=2),
                       sample(MAIN, OTHER, undo=True)):
            self.assertEqual(trips(before, away(), HOME), dict(RETURNED, baseline_on_return=0, baseline_unavailable=1))
        for waiting in (dict(HOME, records=2), dict(HOME, subscriptions=1), dict(HOME, records=None, subscriptions=None),
                        dict(HOME, windows=[MAIN, FLOAT])):
            self.assertEqual(trips(HOME, away(), waiting, HOME), dict(RETURNED, baseline_on_return=0, baseline_later=1))
        for gap in (dict(HOME, generation=1), sample(MAIN, **INVALID), sample(OFF), sample(live(runtime=9))):
            self.assertEqual(trips(HOME, away(), dict(HOME, records=2), gap, HOME),
                             dict(RETURNED, baseline_on_return=0, baseline_interrupted=1))
        # A second visit uses its own baseline, not the first visit's subscriptions.
        again = (HOME, away(), dict(HOME, subscriptions=1), away())
        two = dict(RETURNED, departures=2, returned=2, undo_throughout=2, baseline_interrupted=1)
        self.assertEqual(trips(*again, dict(HOME, subscriptions=1)), two)
        self.assertEqual(trips(*again, HOME), dict(two, baseline_on_return=0, baseline_pending_final=1))
        self.assertEqual(trips(HOME, away(), dict(HOME, records=2), dict(HOME, windows=[MAIN, OTHER]), HOME),
                         dict(RETURNED, baseline_on_return=0, baseline_interrupted=1))
        self.assertEqual(trips(HOME, away(), dict(HOME, windows=[MAIN, OTHER]), HOME),
                         dict(RETURNED, baseline_on_return=0, baseline_interrupted=1))

    def test_cli_additive_redacted_and_no_partial_output(self):
        w = dict(FLOAT, id=87654, runtime=76543, bounds=[12345, 65432, 900, 700])
        move = away(panel_window=w['id'], windows=[MAIN, w], document_bytes=98765)
        source = lines(HOME, move, HOME)
        path = Path(self.enterContext(TemporaryDirectory())) / 'private.txt'
        spliced = trace(HOME, move, HOME, HOME, schema=3)
        spliced[-1]['run_id'] = 'cd34' * 8
        for text, status in (('\n'.join(source), 0), (log(trace(state(), state())), 2), (log(spliced), 2)):
            path.write_text(text, encoding='utf-8-sig')
            with redirect_stdout(StringIO()) as out, redirect_stderr(StringIO()) as err:
                self.assertEqual(dock.main([str(path), '--round-trips']), status)
            self.assertNotRegex(out.getvalue() + err.getvalue(), '87654|76543|12345|65432|98765|private|ab12|pass|ready')
            if status:
                self.assertFalse(out.getvalue())
                self.assertTrue(err.getvalue())
                continue
            report = json.loads(out.getvalue())
            self.assertEqual(report.pop('round_trips'), dict(RETURNED, bytes_changed=1))
            self.assertEqual(report, dock.summarize(source))
            self.assertEqual((report['physical'], report['manual_review']), ('unverified', 'pending'))


if __name__ == '__main__':
    unittest.main()
