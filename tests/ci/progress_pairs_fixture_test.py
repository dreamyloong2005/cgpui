"""Synthetic progress-v1 records only; never launch the native probe."""
import copy
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
from size_tools import progress, progress_pairs as pairs


def fixture(backend='dx12', edit=None):
    first_upload = 196608 if backend == 'dx12' else 4364
    lines = [f'progress-v1 {backend} 0 32902 72 400 240 1.5\tTest adapter']
    elapsed = 0
    for i in range(1321):
        elapsed += 10**8 if i <= 120 else (10**7 if i % 2 else 2 * 10**7)
        upload = (first_upload, 266)[i] if i < 2 else 0
        row = [elapsed, 3 if i % 2 else 40, 100 + i, 10, 75 if i % 2 else 25, 700, 100, upload, 10]
        if edit:
            edit(i, row)
        lines.append(' '.join(map(str, row)))
    return ('\r\n'.join(lines) + '\r\n').encode()


class ProgressPairs(unittest.TestCase):
    def test_launch_boundaries(self):
        for n in range(6, 31, 2):
            self.assertEqual(pairs.launches(n), ['baseline', 'candidate', 'candidate', 'baseline'] * (n // 2))
        for n in (True, 6.0, '6', 0, 4, 7, 31, 32):
            with self.subTest(count=n), self.assertRaises(ValueError):
                pairs.launches(n)

    def test_first_and_parity_follow_native_indices(self):
        for backend, initial in [('dx12', 196608), ('vulkan', 4364)]:
            raw = fixture(backend)
            run = pairs.parse(raw, backend)
            self.assertEqual(run['identity']['initial_upload_bytes'], [initial, 266])
            self.assertEqual(run['first_frame']['interval_ns'], 10**8)
            self.assertEqual(run['first_frame']['new_bytes'], 100)
            all_frames, odd, even = (run['metrics'][p] for p in ('all', 'odd', 'even'))
            self.assertEqual([p['frames'] for p in (all_frames, odd, even)], [1200, 600, 600])
            self.assertEqual(odd['interval_p99_ns'], 10**7)
            self.assertEqual(even['interval_p50_ns'], 2 * 10**7)
            self.assertEqual(all_frames['long_interval_ratio'], 0.5)
            self.assertEqual(odd['new_calls_total'], 3 * 600)
            self.assertEqual(even['new_bytes_total'], sum(range(222, 1421, 2)))
            self.assertEqual(all_frames['new_bytes_p50'], 820)
            self.assertEqual(all_frames['new_bytes_p95'], 1360)
            self.assertEqual(all_frames['new_bytes_p99'], 1408)
            legacy = progress.parse_trace(raw.decode(), backend, 120, 1200)
            self.assertEqual(legacy['first_present_ns'], run['first_frame']['interval_ns'])
            self.assertEqual(legacy['new_bytes']['p99'], all_frames['new_bytes_p99'])
            self.assertEqual(legacy['renderer']['steady_upload_total_bytes'], 0)
            self.assertNotIn('initial_upload_bytes', legacy)

    def test_pairs_are_adjacent_candidate_minus_baseline_not_pooled(self):
        runs = []
        for value in (101, 100, 800, 802, 603, 600, 900, 904, 15, 10, 20, 30):
            def adjust(i, row):
                row[1] = value
                row[6] = 0
            runs.append(pairs.parse(fixture(edit=adjust), 'dx12'))
        summary = pairs.summarize(runs)
        self.assertEqual(summary, json.loads(json.dumps(summary, allow_nan=False)))
        self.assertEqual([r['role'] for r in summary['processes']], pairs.launches(6))
        self.assertTrue(all('role' not in r for r in runs))
        metric = summary['first_frame']['new_calls']
        self.assertEqual(metric['deltas'], [-1, -2, -3, -4, -5, -10])
        self.assertEqual(metric['delta'], dict(min=-10, max=-1, median=-3.5, mad=1.5))
        self.assertEqual(metric['candidate_lower'], 6)
        self.assertEqual(summary['metrics']['odd']['new_calls_total']['deltas'], [600*d for d in metric['deltas']])
        self.assertIsNone(summary['metrics']['all']['queue_submission_p50_ns']['median_change_pct'])
        self.assertEqual(summary['metrics']['all']['interval_p50_ns']['equal'], 6)

    def test_reject_invalid_output_and_devices(self):
        raw = fixture()
        for broken in (raw.decode(), raw[:-20], raw + b'error\n', raw + b'\x00', raw.replace(b'72 ', b'0 ', 1),
                       raw.replace(b'dx12 0', b'dx12 1'), raw.replace(b'dx12', b'vulkan'),
                       raw.replace(b'Test adapter', b''), raw.replace(b'1.5\t', b'nan\t'),
                       raw.replace(b'400 240', b'400 241'), raw.replace(b'700 100', b'7_00 100', 1)):
            with self.assertRaises(ValueError):
                pairs.parse(broken, 'dx12')
        with self.assertRaises(ValueError):
            pairs.parse(fixture('metal'), 'metal')

    def test_workload_every_frame_including_warmup(self):
        for index, field, value in ((0, 7, 0), (1, 7, 0), (2, 7, 1), (120, 3, 9), (121, 8, 9),
                                    (1320, 7, 1), (37, 4, 25), (19, 0, 10), (43, 1, -1), (5, 1, 2**64)):
            def change(i, row):
                if i == index:
                    row[field] = value
            with self.subTest(index=index), self.assertRaises(ValueError):
                pairs.parse(fixture(edit=change), 'dx12')
        missing = fixture(edit=lambda i, row: row.__delitem__(slice(5, None)))
        self.assertIsNone(progress.parse_trace(missing.decode(), 'dx12', 120, 1200)['renderer'])
        with self.assertRaises(ValueError):
            pairs.parse(missing, 'dx12')

    def test_cross_process_comparability(self):
        run = pairs.parse(fixture(), 'dx12')
        for key, value in dict(adapter_luid=74, adapter_name='X', backend='vulkan', vendor_id=23,
                               screen=dict(width=400, height=240, scale=1), initial_upload_bytes=[1200, 266]).items():
            other = copy.deepcopy(run)
            other['identity'][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                pairs.summarize([run] * 11 + [other])
        for n in (0, 8, 11, 14, 64):
            with self.assertRaises(ValueError):
                pairs.summarize([run] * n)

    def test_invalid_even_if_all_summaries_corrupted_equally(self):
        run = pairs.parse(fixture(), 'dx12')
        for group, key, bad in [('identity', 'adapter_luid', True), ('identity', 'screen', None),
                                ('first_frame', 'interval_ns', -1), ('first_frame', 'new_bytes', False),
                                ('metrics', 'all', None), ('metrics', 'odd', {})]:
            other = copy.deepcopy(run)
            other[group][key] = bad
            with self.subTest(key=key), self.assertRaises(ValueError):
                pairs.summarize([other] * 12)


if __name__ == '__main__':
    unittest.main()
