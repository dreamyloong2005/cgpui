"""Synthetic P6 return-time records. No native process, GPU or pixel evidence."""
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.dev import vulkan_damage_samples as instrumented
from scripts.dev.vulkan_damage_plain import parse, summarize
from vulkan_damage_samples_fixture_test import DEVICE, VERIFIED, fixture as timed_fixture


FULL, PARTIAL = 'plain-full', 'plain-partial'


def fixture(mode):
    lines = [f'damage.plain mode={mode} {DEVICE} warmup=120 frames=1200 period=60']
    # Use the synthetic three-image workload's draw counts, not the
    # production validator. Include one measured full-frame fallback.
    frames = timed_fixture('partial' if mode == PARTIAL else 'full').splitlines()[1:-1]
    for i, frame in enumerate(frames):
        draws = 147 if i == 120 else int(frame.partition(' draws=')[2].split()[0])
        # Descending ranks, outliers during warmup, one measured interval
        # above the threshold and one exactly equal to it.
        wall = 100_000_000 if i < 120 else 1320 - i
        interval = 0 if not i else 16_670_000 + wall - 1199
        lines.append(f'damage.return i={i} draws={draws} wall_ns={wall} interval_ns={interval}')
    return '\n'.join([*lines, 'damage.end frames=1320', ''])


class PlainDamage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.verify = instrumented.parse(VERIFIED, 'verify')
        cls.full = parse(fixture(FULL), FULL)
        cls.partial = parse(fixture(PARTIAL), PARTIAL)
        cls.runs = [cls.full, cls.partial, cls.partial, cls.full] * 3

    def test_exclusive_protocol_and_complete_order(self):
        text = fixture(FULL)
        self.assertEqual(parse(text.replace('\n', '\r\n'), FULL), self.full)
        self.assertEqual(self.full['samples'][0], dict(i=0, draws=147, wall_ns=100_000_000, interval_ns=0))
        for mode in ('full', 'verify', PARTIAL, 'unknown'):
            with self.subTest(mode=mode), self.assertRaises(ValueError):
                parse(text, mode)
        rows = text.splitlines()
        for i in (0, 1, 121, 1320, 1321):
            for n in (0, 2):
                with self.subTest(i=i, count=n), self.assertRaises(ValueError):
                    parse('\n'.join(rows[:i] + [rows[i]] * n + rows[i + 1:]), FULL)
        rows[121], rows[122] = rows[122], rows[121]
        for bad in ('\n'.join(rows), text + VERIFIED, timed_fixture('full'), text.replace(FULL, 'full')):
            with self.assertRaises(ValueError):
                parse(bad, FULL)
        with self.assertRaises(ValueError):
            instrumented.parse(text, 'full')

    def test_strict_fields_workload_and_clock(self):
        text = fixture(PARTIAL)
        self.assertIn('interval_ns=16670001', text)
        parse(text.replace('interval_ns=16670001', 'interval_ns=1200'), PARTIAL)
        for old, new in (
                ('luid=23', 'luid=0'), ('vendor=7', f'vendor={2**32}'), ('software=0', 'software=1'),
                ('vendor=7', 'vendor=0'), ('interval_ns=16670001', 'interval_ns=1199'),
                ('width=960', 'width=961'), ('height=540', 'height=540 height=540'),
                ('period=60', 'period=61'), ('warmup=120', 'warmup=119'), ('frames=1200', 'frames=1201'),
                ('i=1 ', 'i=01 '), ('i=0 ', 'i=0 i=0 '), ('draws=147', 'draws=15'),
                ('wall_ns=100000000', 'wall_ns=0'), ('wall_ns=100000000', f'wall_ns={2**64}'),
                ('interval_ns=0', 'interval_ns=1'), ('interval_ns=16670001', 'interval_ns=0'),
                ('draws=21', 'draws=21 gpu_ns=8'), ('damage.return', 'damage.frame'),
                ('damage.end frames=1320', 'damage.end frames=1200')):
            self.assertIn(old, text)
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                parse(text.replace(old, new, 1), PARTIAL)

    def test_draw_counts_and_reduction_after_warmup(self):
        full, partial = fixture(FULL), fixture(PARTIAL)
        # Both counts occur elsewhere, but neither can result from any
        # preceding badge position available at this frame.
        for old, new in (('i=1 draws=147', 'i=1 draws=21'), ('i=90 draws=15', 'i=90 draws=27')):
            self.assertIn(old, partial)
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                parse(partial.replace(old, new, 1), PARTIAL)
        self.assertIn('i=121 draws=27', partial)
        for draws in (0, 3, 6, 9, 12, 16, 18, 24, 30, 144, 146, 150):
            with self.subTest(draws=draws), self.assertRaises(ValueError):
                parse(partial.replace('i=121 draws=27', f'i=121 draws={draws}'), PARTIAL)
        self.assertIn('i=120 draws=147', full)
        with self.assertRaises(ValueError):
            parse(full.replace('i=120 draws=147', 'i=120 draws=27'), FULL)
        warm_only = '\n'.join(partial.splitlines()[:121] + full.splitlines()[121:])
        with self.assertRaises(ValueError):
            parse(warm_only, PARTIAL)
        parse(warm_only.replace('i=120 draws=147', 'i=120 draws=27'), PARTIAL)

    def test_revalidate_balanced_pairs_and_adapter(self):
        runs = self.runs
        self.assertEqual(summarize(self.verify, runs + runs[:4])['paired']['pairs'], 8)
        for bad in (runs[:-4], runs[:-2], runs[:-1], runs + runs[:2], [self.full, self.partial] * 6):
            with self.assertRaises(ValueError):
                summarize(self.verify, bad)
        for change in (dict(luid=24), dict(vendor=8), dict(partial=0)):
            with self.subTest(change=change), self.assertRaises(ValueError):
                summarize(dict(self.verify, **change), runs)
        timed = instrumented.parse(timed_fixture('full'), 'full')
        rows = self.full['samples']
        for bad in (timed, dict(timed, mode=FULL), dict(self.full, luid=24), dict(self.full, vendor=8),
                    dict(self.full, samples=rows[:-1]),
                    dict(self.full, samples=[*rows[:-1], dict(rows[-1], gpu_ns=90)]),
                    dict(self.full, samples=[*rows[:-1], dict(rows[-1], wall_ns=True)])):
            with self.assertRaises(ValueError):
                summarize(self.verify, [*runs[:-1], bad])

    def test_nearest_rank_and_physical_pair_direction(self):
        def slower(run, delta):
            return dict(run, samples=[dict(r, wall_ns=r['wall_ns'] + delta) for r in run['samples']])
        report = summarize(self.verify, [self.full, slower(self.partial, 30), self.partial, slower(self.full, 10)] * 3)
        json.dumps(report, allow_nan=False)
        self.assertEqual(report['verification'], self.verify)
        self.assertEqual(report['identity'], {k: v for k, v in self.full.items() if k not in ('mode', 'samples')})
        self.assertEqual([p['mode'] for p in report['processes']], [FULL, PARTIAL, PARTIAL, FULL] * 3)
        metrics = report['processes'][2]['metrics']
        expected = dict(draws=20 * (43 * 15 + 14 * 21 + 3 * 27) - 27 + 147, reduced_frames=1199,
                        full_frames=1, long_interval_ratio=1 / 1200)
        for rank, value in ((50, 600), (95, 1140), (99, 1188)):
            expected[f'wall_p{rank}_ns'] = value
            expected[f'interval_p{rank}_ns'] = 16_670_000 + value - 1199
        self.assertEqual(metrics, expected)
        self.assertEqual(report['modes'][FULL]['draws']['median'], 147 * 1200)
        self.assertEqual(report['modes'][FULL]['full_frames']['median'], 1200)
        self.assertEqual(report['modes'][PARTIAL]['wall_p50_ns']['mad'], 15)
        self.assertEqual(report['paired']['pairs'], 6)
        paired = report['paired']['metrics']
        self.assertEqual(paired['wall_p50_ns']['deltas'], [30, -10] * 3)
        self.assertEqual(paired['draws']['partial_lower'], 6)
        self.assertIsNone(paired['reduced_frames']['median_change_pct'])


if __name__ == '__main__':
    unittest.main()
