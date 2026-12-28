"""Paired native SVG timing: alternating order, launch/steady isolation and descriptive statistics."""
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools.svg_pairs import summarize


def runs(starts=2, steady=2, frames=2):
    result = []
    for mode, pairs in [('start', starts), ('steady', steady)]:
        for pair in range(1, pairs + 1):
            order = ('release', 'archive') if pair % 2 else ('archive', 'release')
            for variant in order:
                row = dict(mode=mode, variant=variant, pair=pair, first_present_ns=100, elapsed_ns=1000)
                if mode == 'start':
                    row.update(launch_to_present_ns=200)
                else:
                    row.update(first_present_ns=900, interval_ns=[150] * frames, frame_ns=[20] * frames,
                               paint_ns=[1] * frames, submit_ns=[0] * frames, upload_bytes=[0] * frames)
                result.append(row)
    return result


class SvgPairsTests(unittest.TestCase):
    def test_launch_samples_exclude_steady_and_process_teardown(self):
        raw = runs(starts=30)
        for row in raw[:60]:
            row['first_present_ns'] = row['pair'] + (100 if row['variant'] == 'archive' else 0)
        result = summarize(raw)
        first = result['start']['first_present_ns']
        self.assertEqual(first['release'], {'p50': 15, 'p95': 29, 'p99': 30})
        self.assertEqual(first['archive'], {'p50': 115, 'p95': 129, 'p99': 130})
        self.assertEqual(first['paired']['higher'], 30)
        self.assertEqual(first['paired']['median_delta'], 100)
        self.assertEqual(result['start']['elapsed_ns']['release']['p50'], 1000)
        self.assertEqual(result['review'], ['start.first_present_ns'])
        self.assertTrue(result['short_run'])
        json.dumps(result, allow_nan=False)

    def test_launch_includes_initialization_but_not_process_teardown(self):
        raw = runs()
        raw[1]['launch_to_present_ns'] = 255
        self.assertEqual(summarize(raw)['review'], ['start.launch_to_present_ns'])
        for bad in (99, 1001, None, True):
            with self.assertRaises(ValueError):
                summarize([raw[0] | {'launch_to_present_ns': bad}, *raw[1:]])

    def test_pooled_samples_do_not_replace_paired_p95_or_dispersion(self):
        raw = runs(1, 3, 20)
        # Run P95s are (100,120), (200,180), (100,110). Archive comes first in pair 2.
        for row, tail in zip(raw[2:], (100, 120, 180, 200, 100, 110)):
            row['frame_ns'] = [0] * 18 + [tail, 300]
        stats = summarize(raw)['steady']['frame_ns']
        self.assertEqual(stats['by_pair'][1], dict(pair=2, release=dict(p50=0, p95=200, p99=300),
                                                  archive=dict(p50=0, p95=180, p99=300)))
        self.assertEqual(stats['paired'], dict(median_delta=10, median_pct=10, lower=1, equal=0, higher=2,
                                              release_mad=0, archive_mad=10, delta_mad=10))
        self.assertEqual(stats['p95_delta'], -20)
        self.assertEqual(stats['p95_delta_pct'], -10)
        self.assertEqual(summarize(raw)['review'], ['steady.frame_ns'])

    def test_zero_baseline_has_no_relative_change_or_division(self):
        raw = runs()
        raw[5]['upload_bytes'] = [8, 8]
        result = summarize(raw)
        upload = result['steady']['upload_bytes']
        self.assertIsNone(upload['p95_delta_pct'])
        self.assertIsNone(upload['paired']['median_pct'])
        self.assertEqual(upload['p95_delta'], 8)
        self.assertEqual(upload['paired']['median_delta'], 4)
        self.assertEqual(upload['paired']['equal'], 1)
        self.assertEqual(result['review'], [])
        raw[7]['upload_bytes'] = [4, 4]
        self.assertIsNone(summarize(raw)['steady']['upload_bytes']['paired']['median_pct'])

    def test_sample_counts_and_review_threshold_are_not_an_approval(self):
        raw = runs(30, 5, 1200)
        for row in raw:
            if row['variant'] == 'archive':
                row.update(first_present_ns=105, elapsed_ns=1051)
        result = summarize(raw)
        self.assertFalse(result['short_run'])
        self.assertEqual(result['review'], ['start.elapsed_ns'])
        self.assertEqual((result['start_pairs'], result['steady_pairs'], result['frames_per_run']), (30, 5, 1200))
        for sizes in [(29, 5, 1200), (30, 4, 1200), (30, 5, 1199)]:
            self.assertTrue(summarize(runs(*sizes))['short_run'])

    def test_reject_missing_reordered_or_mismatched_runs(self):
        raw = runs()
        for bad in ([], raw[:-1], raw[1:], raw[:4], raw[4:], raw[:2] + [raw[3], raw[2]] + raw[4:],
                    raw[:2] + raw[:2] + raw[4:], raw[2:], [None, *raw[1:]]):
            with self.assertRaises(ValueError):
                summarize(bad)
        for key, bad in [('mode', 'pixel'), ('pair', True), ('pair', 1.0), ('pair', 0),
                         ('variant', 'release'), ('variant', 'debug'), ('elapsed_ns', 0),
                         ('first_present_ns', -1), ('first_present_ns', True)]:
            with self.subTest(key=key, bad=bad), self.assertRaises(ValueError):
                summarize([raw[0], raw[1] | {key: bad}, *raw[2:]])

    def test_reject_bad_steady_samples_or_different_lengths(self):
        for key in ('interval_ns', 'frame_ns', 'submit_ns', 'upload_bytes'):
            for bad in ([], None, 5, [2], [3, True], [-1, 4], [4.0, 2]):
                raw = runs()
                raw[-1][key] = bad
                with self.subTest(key=key, bad=bad), self.assertRaises(ValueError):
                    summarize(raw)
        for raw in (runs()[:6] + runs(frames=3)[6:], runs()[:-1] + [runs()[-1] | dict(interval_ns=[1, 0])]):
            with self.assertRaises(ValueError):
                summarize(raw)


if __name__ == '__main__':
    unittest.main()
