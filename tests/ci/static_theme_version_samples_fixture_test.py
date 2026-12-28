"""Synthetic version pair evidence only. No desktop, executable or hardware."""
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.dev.static_theme_samples import ORDER, parse
from scripts.dev.static_theme_version_samples import launches, summarize, validate_run
from static_theme_samples_fixture_test import fixture


def version_fixture(mode, observed=0):
    return (fixture(mode, observed).replace('commands=8 ', 'commands=1001 ')
            .replace('draws=3 ', 'draws=1001 ').replace('uploads=3 ', 'uploads=0 '))


def adjust(run, step=0, two=()):
    rows = [dict(r, elapsed_ns=r['elapsed_ns'] + 21 + step * r['i'],
                 attempts=2 if r['i'] in two else r['attempts'],
                 calls=r['calls'] + step, bytes=r['bytes'] + step * 3)
            for r in run['samples']]
    return dict(run, samples=rows)


class ThemeVersions(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.a, cls.b = [parse(version_fixture(m), m) for m in ORDER[:2]]
        cls.block = [cls.a, cls.a, cls.b, cls.b, cls.b, cls.b, cls.a, cls.a]

    def test_launch_order_is_balanced_per_mode(self):
        ab = ['baseline', 'candidate']
        for n in (6, 8, 30):
            order = launches(n)
            self.assertEqual(len(order), n * 4)
            for role in ab:
                self.assertEqual([m for r, m in order if r == role], list(ORDER) * (n // 2))
            for mode in ORDER[:2]:
                self.assertEqual([r for r, m in order if m == mode], (ab + ab[::-1]) * (n // 2))
        for n in (True, 4, 7, 32, 6.0):
            with self.assertRaises(ValueError):
                launches(n)

    def test_version_deltas_keep_sign_and_workload(self):
        a, b = self.a, self.b
        runs = [a, adjust(a, 3), b, adjust(b, 7), adjust(b, 9), b, adjust(a, 1), a] * 3
        result = summarize(runs)
        json.dumps(result, allow_nan=False)
        self.assertEqual(result['pairs_per_mode'], 6)
        self.assertEqual(result['identity']['luid'], 123)
        self.assertEqual([(p['role'], p['mode']) for p in result['processes']], launches(6))
        stable, alternate = (result['modes'][m] for m in ORDER[:2])
        self.assertEqual(stable['first_frame']['first_frame_ns']['deltas'], [21] * 6)
        stats = stable['metrics']['all']
        self.assertEqual(stats['interval_p99_ns']['deltas'], [3, 1] * 3)
        self.assertEqual(stats['calls_total']['delta']['median'], 2400)
        self.assertEqual(stats['bytes_total']['candidate_higher'], 6)
        self.assertEqual(stats['attempts_total']['baseline_median'], 1202)
        self.assertEqual(stats['retried_frames']['candidate_median'], 1)
        self.assertIsNone(stats['uploads_total']['median_change_pct'])
        self.assertEqual(alternate['metrics']['odd']['dark_frames']['candidate_median'], 600)
        self.assertEqual(alternate['metrics']['even']['interval_p95_ns']['deltas'], [7, 9] * 3)
        self.assertNotIn('render_p95_ns', alternate['metrics']['all'])

    def test_missing_attempt_buckets_do_not_shift_subsequent_pairs(self):
        runs = self.block * 3
        runs[0] = adjust(self.a, two=[122])  # Only baseline has a two-attempt frame.
        runs[6] = adjust(self.a, two=[124])  # Only candidate, in the next BA pair.
        runs[8] = adjust(self.a, 8, [125])
        runs[9] = adjust(self.a, 3, [125])
        result = summarize(runs)
        self.assertEqual(result['processes'][0]['admission']['more']['frames'], 1)
        buckets = result['modes']['stable']['attempts']
        self.assertEqual(buckets['one']['matched_pairs'], 6)
        self.assertEqual(buckets['two']['pair_indices'], [2])
        self.assertEqual(buckets['two']['metrics']['calls']['deltas'], [-5])
        self.assertEqual(buckets['two']['metrics']['bytes']['candidate_lower'], 1)
        self.assertEqual(result['modes']['alternate']['attempts']['two'],
                         dict(matched_pairs=0, pair_indices=[], metrics={}))

    def test_reject_work_changes_including_first_warmup_and_retry(self):
        for i, key in ((0, 'commands'), (120, 'draws'), (121, 'uploads'), (1320, 'commands')):
            rows = self.a['samples'].copy()
            rows[i] = dict(rows[i], **{key: 1})
            bad = dict(self.a, samples=rows)
            with self.assertRaises(ValueError):
                validate_run(bad)
            if i == 121:
                with self.assertRaises(ValueError):
                    summarize([bad, *(self.block * 3)[1:]])
        for item in (dict(software=1), dict(luid=0), dict(backend='metal')):
            with self.assertRaises(ValueError):
                validate_run(dict(self.a, **item))

    def test_campaign_and_version_identity(self):
        runs = self.block * 3
        for bad in (runs[:-1], runs[:-4], [self.b, *runs[1:]]):
            with self.assertRaises(ValueError):
                summarize(bad)
        for field, value in (('luid', 456), ('scale_milli', 1250), ('backend', 'vulkan')):
            changed = [dict(run, **{field: value}) if role == 'candidate' else run
                       for run, (role, _) in zip(runs, launches(6), strict=True)]
            with self.assertRaises(ValueError):
                summarize(changed)


if __name__ == '__main__':
    unittest.main()
