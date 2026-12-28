"""Synthetic common-clock labels only. No device or physical sign-off."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
from physical_progress.edges import analyze


def trial(keys, colors, *, window=3, start=0):
    keyboard = {'u': 'up', 'd': 'down', '?': 'unknown'}
    bar = {'b': 'blue', 'g': 'green', '?': 'unknown'}
    samples = [(start + i, keyboard[k], bar[c])
               for i, (k, c) in enumerate(zip(keys, colors, strict=True))]
    return analyze(samples, window_ticks=window)


class OpticalEdges(unittest.TestCase):
    def test_release_does_not_rebase_the_clock(self):
        start = 2**54 + 1
        for keys in ('uuddddd', 'uuduuuu', 'uuddddu'):
            with self.subTest(keys=keys):
                self.assertEqual(trial(keys, 'bbbbggg', start=start),
                                 dict(status='observed', reason='blue_to_green', key_tick=start + 2,
                                      green_tick=start + 4, delta_ticks=2))

    def test_first_green_counts_not_its_confirmation(self):
        for delta in range(4):
            row = trial('uuddddd', 'b' * (delta + 2) + 'g' * (5 - delta))
            self.assertEqual(row['status'], 'observed')
            self.assertEqual(row['delta_ticks'], delta)
        self.assertEqual(trial('uudd', 'bbgg')['delta_ticks'], 0)

    def test_full_window_failure_is_not_a_truncated_capture(self):
        for colors, status, reason in [
                ('bbbbb', 'dropped', 'window_truncated'),
                ('bbbbbg', 'dropped', 'green_unconfirmed'),
                ('bbbbbb', 'failed', 'no_response'),
                ('bbbbbbg', 'failed', 'late_response'),
                ('bbbbbbgg', 'failed', 'late_response'),
                ('bbbgbgg', 'failed', 'color_reverted'),
                ('bbbgggb', 'failed', 'color_reverted')]:
            with self.subTest(colors=colors):
                row = trial('uu' + 'd' * (len(colors) - 2), colors)
                self.assertEqual((row['status'], row['reason']), (status, reason))
                self.assertEqual(row['key_tick'], 2)

    def test_missing_or_ambiguous_edges(self):
        for keys, colors, reason in [
                ('', '', 'missing_baseline'), ('uddd', 'bbgg', 'missing_baseline'),
                ('uuddd', 'bgggg', 'missing_baseline'), ('uuuuu', 'bbbbb', 'missing_key'),
                ('uuudd', 'bbggg', 'green_before_key'), ('uududd', 'bbbbgg', 'repeated_key'),
                ('uudud', 'bbggg', 'repeated_key'), ('uu?dd', 'bbbgg', 'unknown_sample'),
                ('uuddd', 'bbgg?', 'unknown_sample')]:
            with self.subTest(keys=keys, colors=colors):
                row = trial(keys, colors)
                self.assertEqual((row['status'], row['reason']), ('dropped', reason))
                self.assertNotIn('delta_ticks', row)

    def test_discontinuity_after_confirmation_also_drops_the_trial(self):
        for tick in (2, 3, 5):
            samples = [(0, 'up', 'blue'), (1, 'up', 'blue'), (2, 'down', 'green'),
                       (3, 'up', 'green'), (tick, 'up', 'green')]
            self.assertEqual(analyze(samples, window_ticks=2),
                             dict(status='dropped', reason='discontinuous_ticks'))

    def test_invalid_types_and_labels_fail_even_after_a_quality_problem(self):
        for bad in (None, {}, (), (0, 'up'), (0, 'up', 'blue', None), (-1, 'up', 'blue'),
                    (True, 'up', 'blue'), (1.0, 'up', 'blue'), (0, True, 'blue'),
                    (0, 'right', 'blue'), (0, 'up', 'BLUE'), (0, 'up', [])):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                analyze([(0, 'unknown', 'unknown'), bad], window_ticks=3)
        for window in (True, None, '1', 2.0, 0, -1):
            with self.subTest(window=window), self.assertRaises(ValueError):
                analyze([], window_ticks=window)
        with self.assertRaises(ValueError):
            analyze(None, window_ticks=3)


if __name__ == '__main__':
    unittest.main()
