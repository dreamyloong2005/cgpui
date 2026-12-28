"""Correlate synthetic display decreases with the original window, not a later drag."""
import json
import unittest

from dock_manual_placement_fixture_test import live
from dock_manual_report_fixture_test import LEFT, RIGHT, dock
from dock_manual_transitions_fixture_test import INVALID, OFF, POST_DECREASE, lines, sample, transitions


IDLE = dict(live(), platform_capture=False)
HELD = dict(IDLE, captured=True, platform_capture=True)
DRAG = dict(HELD, dragging=True)
OTHER = dict(IDLE, id=2, runtime=22)
START = sample(DRAG, preview=2)


def reduced(*windows, **changes):
    return sample(*windows, displays=[LEFT], **changes)


def recovery(*samples):
    return transitions(*samples)['post_decrease']


class DockManualRecovery(unittest.TestCase):
    def test_immediate_clear_follows_unique_capture_even_without_drag(self):
        for source in (HELD, DRAG, dict(DRAG, platform_capture=None)):
            with self.subTest(source=source):
                before = sample(OTHER, source)
                end = reduced(IDLE, OTHER)
                self.assertEqual(recovery(before, end), dict(POST_DECREASE, clear_on_decrease=1))
                for windows in ((live(), OTHER), (IDLE, dict(OTHER, platform_capture=None))):
                    self.assertEqual(recovery(before, reduced(*windows)),
                                     dict(POST_DECREASE, platform_unknown_on_decrease=1))

    def test_delayed_clear_waits_for_every_signal_including_detach_preview(self):
        platform_held = dict(IDLE, platform_capture=True)
        frames = (START, reduced(DRAG, preview=0), reduced(dict(platform_held, dragging=True), preview=0),
                  reduced(platform_held, preview=0), reduced(IDLE, preview=0))
        totals = dict(POST_DECREASE, captured_samples=1, dragging_samples=2,
                      platform_capture_samples=3, preview_samples=4)
        self.assertEqual(recovery(*frames), dict(totals, pending_final=1))
        self.assertEqual(recovery(*frames, reduced(IDLE)), dict(totals, clear_later=1))
        self.assertEqual(recovery(*frames, reduced(live())), dict(totals, platform_unknown_later=1))

    def test_each_residual_alone_blocks_clear_and_later_release_is_not_double_counted(self):
        for signal in ('captured', 'dragging', 'platform_capture'):
            with self.subTest(signal=signal):
                residual = reduced(dict(IDLE, **{signal: True}))
                totals = dict(POST_DECREASE, **{signal + '_samples': 1})
                self.assertEqual(recovery(START, residual), dict(totals, pending_final=1))
                self.assertEqual(recovery(START, residual, reduced(IDLE), reduced(DRAG), reduced(IDLE)),
                                 dict(totals, clear_later=1))

    def test_missing_or_untrusted_source_never_bridges_a_gap(self):
        for gap in (reduced(), reduced(OFF), reduced(dict(IDLE, id=2)), reduced(dict(IDLE, runtime=22)),
                    reduced(IDLE, **INVALID), sample(IDLE, displays=[])):
            with self.subTest(gap=gap):
                self.assertEqual(recovery(START, reduced(HELD), gap, reduced(IDLE)),
                                 dict(POST_DECREASE, captured_samples=1, platform_capture_samples=1, interrupted=1))
        self.assertEqual(recovery(START, reduced(OTHER), reduced(IDLE)), dict(POST_DECREASE, interrupted=1))

    def test_takeover_or_reacquisition_cannot_resolve_original_decrease(self):
        for signal in ('captured', 'dragging', 'platform_capture'):
            for changed in (reduced(IDLE, dict(OTHER, **{signal: True})), reduced(dict(IDLE, **{signal: True}))):
                with self.subTest(changed=changed):
                    self.assertEqual(recovery(START, reduced(IDLE, preview=0), changed, reduced(IDLE)),
                                     dict(POST_DECREASE, preview_samples=1, input_changed=1))
        self.assertEqual(recovery(START, reduced(IDLE, dict(OTHER, captured=True)), reduced(IDLE)),
                         dict(POST_DECREASE, input_changed=1))

    def test_reconnect_or_further_decrease_ends_previous_observation(self):
        waiting = dict(POST_DECREASE, captured_samples=1, dragging_samples=1, platform_capture_samples=1)
        self.assertEqual(recovery(START, reduced(DRAG), sample(IDLE)),
                         dict(waiting, display_count_changed=1))
        triple = sample(DRAG, displays=[LEFT, RIGHT, dict(LEFT, work=[1600, 0, 900, 800])])
        counts = recovery(triple, sample(DRAG), reduced(IDLE), START, reduced(IDLE))
        self.assertEqual(counts, dict(waiting, display_count_changed=1, clear_on_decrease=2))

    def test_same_count_topology_change_interrupts_but_reordering_does_not(self):
        held = dict(POST_DECREASE, captured_samples=1, platform_capture_samples=1)
        for output in (RIGHT, dict(LEFT, units=2), dict(LEFT, scale=2), dict(LEFT, work=[0, 0, 1600, 900])):
            self.assertEqual(recovery(START, reduced(HELD), sample(IDLE, displays=[output])),
                             dict(held, interrupted=1))
        triple = sample(DRAG, displays=[LEFT, LEFT, RIGHT])
        self.assertEqual(recovery(triple, sample(HELD), sample(IDLE, displays=[RIGHT, LEFT])),
                         dict(held, clear_later=1))
        four = sample(DRAG, displays=[LEFT, LEFT, RIGHT, RIGHT])
        self.assertEqual(recovery(four, dict(triple, windows=[HELD]), sample(IDLE, displays=[LEFT, RIGHT, RIGHT])),
                         dict(held, interrupted=1))

    def test_reappearing_preview_is_new_input(self):
        for target in (0, 1):
            self.assertEqual(recovery(START, reduced(HELD), reduced(HELD, preview=target), reduced(IDLE)),
                             dict(POST_DECREASE, captured_samples=1, platform_capture_samples=1, input_changed=1))

    def test_never_arm_on_idle_ambiguous_or_unknown_display_transition(self):
        for start in (sample(IDLE), sample(DRAG, **INVALID), sample(DRAG, displays=[]),
                      sample(DRAG, dict(OTHER, captured=True)), sample(dict(DRAG, platform_capture=False)),
                      sample(dict(IDLE, dragging=True)), sample(DRAG, dict(OTHER, platform_capture=True))):
            with self.subTest(start=start):
                self.assertEqual(recovery(start, reduced(IDLE)), POST_DECREASE)
        self.assertEqual(recovery(START, reduced(DRAG, **INVALID), reduced(IDLE)), POST_DECREASE)
        self.assertEqual(recovery(START, sample(DRAG, displays=[]), reduced(IDLE)), POST_DECREASE)

    def test_live_only_counts_without_identifiers_or_physical_verdict(self):
        w = dict(DRAG, id=87654, runtime=76543, bounds=[12345, 65432, 900, 700])
        trace = lines(sample(w), reduced(w, preview=87654))
        result = dock.summarize(trace, transitions=True)
        self.assertEqual(result['transitions']['post_decrease'], dict(
            POST_DECREASE, captured_samples=1, dragging_samples=1, platform_capture_samples=1,
            preview_samples=1, pending_final=1))
        self.assertNotRegex(json.dumps(result), '87654|76543|12345|65432|private|ab12|pass|ready')
        self.assertEqual((result['scope'], result['physical'], result['manual_review']),
                         ('observation_only', 'unverified', 'pending'))
        del result['transitions']
        self.assertEqual(result, dock.summarize(trace))


if __name__ == '__main__':
    unittest.main()
