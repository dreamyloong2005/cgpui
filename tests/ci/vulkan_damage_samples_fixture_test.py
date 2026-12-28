"""Synthetic P6 protocol tests, not GPU measurements or pixel comparisons."""
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.dev.vulkan_damage_samples import parse
from scripts.dev.vulkan_damage_summary import ABBA, summarize


DEVICE = 'luid=23 vendor=7 software=0 width=960 height=540'
VERIFIED = f'damage.verified {DEVICE} frames=1320 period=60 partial=1200\n'


def fixture(mode):
    lines = [f'damage.begin mode={mode} {DEVICE} warmup=120 frames=1200 period=60 '
             'device=9 driver=48 bits=36 tick_ps=1000 present_mode=2']
    for i in range(1320):
        partial = i >= 3 and mode == 'partial'
        region, draws = 'x=0 y=0 w=960 h=540', 147
        if partial:
            # Three-image round robin. The first three steps after the
            # badge wraps must still cover its previous rightmost position.
            x = 300 + 4 * (i % 60 if i % 60 < 3 else i % 60 - 3)
            width = 367 if i % 60 < 3 else 151
            cards = sum(x < end and x + width > end - 120 for end in range(120, 961, 120)) * 2
            region, draws = f'x={x} y=218 w={width} h=103', 3 * cards + 3
        interval = 0 if not i else 16_670_000 + (i == 120)
        lines.append(f'damage.frame i={i} image={i % 3} {region} reused={int(i >= 3 and not partial)} '
                     f'copies=0 map_bytes=64 draws={draws} gpu_ns={5000 if i < 120 else i - 119} '
                     'record_ns=4 prepare_ns=5 submit_ns=6 wait_ns=70 acquire_ns=1 present_ns=2 '
                     f'wall_ns=90 interval_ns={interval} local_bytes={5000 if i < 120 else i} '
                     'nonlocal_bytes=0 private_bytes=1234')
    return '\n'.join([*lines, 'damage.end frames=1320', ''])


class DamageSamples(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.verify = parse(VERIFIED, 'verify')
        cls.full = parse(fixture('full'), 'full')
        cls.partial = parse(fixture('partial'), 'partial')

    def test_pixel_protocol(self):
        self.assertEqual(parse('native info\n' + VERIFIED + 'done\n', 'verify'), self.verify)
        for bad in ('', VERIFIED * 2, VERIFIED + 'damage.', VERIFIED + ' damage.unknown data=5\n',
                    VERIFIED.replace('vendor=7', 'vendor=0'),
                    VERIFIED.replace('partial=1200', 'partial=0'), VERIFIED.replace('partial=1200', 'partial=1201'),
                    VERIFIED.replace('1320', '1200'), VERIFIED.replace('software=0', 'software=1'),
                    VERIFIED.replace('width=960', 'width=960 width=960'), VERIFIED.replace('luid=23', 'luid=0'),
                    VERIFIED.replace('luid=23', f'luid={2**64}'), VERIFIED.replace('height=540', 'height=54')):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                parse(bad, 'verify')

    def test_shutdown_failure_invalidates_complete_logs(self):
        error = 'CGPUI: Vulkan shutdown wait failed (-1); retaining device and pending resources until process exit\n'
        for mode, valid in [('verify', VERIFIED), ('partial', fixture('partial'))]:
            for text in (error + valid, valid + error):
                with self.assertRaisesRegex(ValueError, 'retirement'):
                    parse(text, mode)

    def test_missing_duplicate_or_mislabelled_records(self):
        text = fixture('full')
        self.assertEqual(parse(text.replace('\n', '\r\n'), 'full'), self.full)
        lines = text.splitlines(keepends=True)
        for i in (0, 1, 121, -2, -1):
            for count in (0, 2):
                with self.subTest(i=i, count=count), self.assertRaises(ValueError):
                    parse(''.join(lines[:i] + [lines[i]] * count + (lines[i + 1:] if i != -1 else [])), 'full')
        for mode in ('verify', 'partial', 'unknown'):
            with self.assertRaises(ValueError):
                parse(text, mode)

    def test_strict_evidence(self):
        text = fixture('partial')
        for old, new in (
                ('tick_ps=1000', 'tick_ps=0'), ('present_mode=2', 'present_mode=3'), ('bits=36', 'bits=35'),
                ('warmup=120', 'warmup=１２０'), ('driver=48', f'driver={2**32}'), ('device=9', 'device=-1'),
                ('period=60', 'period=60 foo=0'), ('height=540', 'height=540 '), ('vendor=7 ', 'vendor=7\t'),
                ('i=0', 'i=00'), ('i=1319', 'i=0'), ('w=960', 'w=900'), ('x=300', 'x=301'),
                ('y=0', 'y=1'), ('w=151', 'w=0'), ('reused=0', 'reused=1'), ('copies=0', 'copies=1'),
                ('image=2', 'image=9'), ('h=540 reused=0', 'h=540 reused=2'),
                ('gpu_ns=5000', 'gpu_ns=0'), ('wall_ns=90', 'wall_ns=0'), ('map_bytes=64', 'map_bytes=0'),
                ('draws=147', 'draws=0'), ('interval_ns=16670000', 'interval_ns=0'), ('private_bytes=1234', ''),
                ('private_bytes=1234', 'private_bytes=0'), ('i=1 ', 'i=1 i=2 '), ('end frames=1320', 'end')):
            with self.subTest(field=old), self.assertRaises(ValueError):
                parse(text.replace(old, new, 1), 'partial')

    def test_no_false_regional_pass(self):
        partial = fixture('partial')
        full = fixture('full')
        for text, mode in ((partial.replace('partial', 'full'), 'full'),
                           (full.replace('full', 'partial'), 'partial'),
                           (partial.replace('w=151 h=103 reused=0', 'w=151 h=103 reused=1', 1), 'partial'),
                           (partial.replace('i=120 image=0', 'i=120 image=3'), 'partial'),
                           ('\n'.join(partial.splitlines()[:121] + full.splitlines()[121:]), 'partial')):
            with self.assertRaises(ValueError):
                parse(text, mode)

    def test_same_image_history_not_preceding_frame(self):
        log = fixture('partial')
        for old, new in (('i=3 image=0', 'i=3 image=1'), ('w=367', 'w=151'), ('h=103', 'h=102'),
                         ('draws=15', 'draws=21'), ('draws=27', 'draws=15'), ('y=218', 'y=217')):
            self.assertIn(old, log)
            with self.subTest(old=old), self.assertRaisesRegex(ValueError, 'render area or draw count'):
                parse(log.replace(old, new, 1), 'partial')

    def test_cpu_stages_fit_enclosing_call(self):
        stages = 'record_ns=4 prepare_ns=5 submit_ns=6 wait_ns=70 acquire_ns=1 present_ns=2'
        full = fixture('full')
        for times in (' '.join(key.split('=')[0] + '=0' for key in stages.split()),
                      stages.replace('wait_ns=70', 'wait_ns=73')):
            with self.subTest(times=times), self.assertRaisesRegex(ValueError, 'CPU stages'):
                parse(full.replace(stages, times, 1), 'full')
        # GPU work retires asynchronously and has a different enclosing interval.
        self.assertEqual(parse(full.replace('wall_ns=90', 'wall_ns=88', 1), 'full')['samples'][0]['gpu_ns'], 5000)

    def test_full_redraw_after_local_pass_cannot_reuse_local_commands(self):
        lines = fixture('partial').splitlines()
        full = fixture('full').splitlines()
        # Image 2 is last updated regionally at 1259; use a fourth image
        # in its place until the badge returns to the same step at 1319.
        for i in range(1262, 1319, 3):
            lines[i + 1] = lines[i + 1].replace('image=2', 'image=3')
        lines[1263] = full[1263].replace('image=2', 'image=3').replace('reused=1', 'reused=0')
        lines[1320] = full[1320]
        with self.assertRaisesRegex(ValueError, 'reuse'):
            parse('\n'.join(lines), 'partial')
        lines[1320] = lines[1320].replace('reused=1', 'reused=0')
        self.assertEqual(parse('\n'.join(lines), 'partial')['samples'][-1]['draws'], 147)

    def test_limit_distinct_recordings_not_image_number(self):
        lines = fixture('full').splitlines()
        for i in range(33):
            line = lines[i + 1].replace(f'image={i % 3}', f'image={i + 100}').replace('reused=1', 'reused=0')
            lines[i + 1] = line
        for i in range(33, 1320):
            lines[i + 1] = lines[i + 1].replace(f'image={i % 3}', f'image={100 + i % 3}')
        with self.assertRaisesRegex(ValueError, 'recording'):
            parse('\n'.join(lines), 'full')
        lines[33] = lines[33].replace('image=132', 'image=101')
        self.assertEqual(parse('\n'.join(lines), 'full')['samples'][31]['image'], 131)

    def test_pairs_reject_mixed_runs(self):
        runs = [self.full, self.partial, self.partial, self.full] * 3
        for bad in (runs[:-4], runs[:-2], runs[:-1], runs[::-1][1:] + runs[:1]):
            with self.assertRaises(ValueError):
                summarize(self.verify, bad)
        for field in ('luid', 'driver', 'device', 'vendor', 'bits', 'tick_ps', 'present_mode'):
            changed = dict(runs[1], **{field: 1 if field == 'present_mode' else runs[1][field] + 1})
            with self.subTest(field=field), self.assertRaises(ValueError):
                summarize(self.verify, [runs[0], changed, *runs[2:]])
        with self.assertRaises(ValueError):
            summarize(dict(self.verify, luid=24), runs)
        with self.assertRaises(ValueError):
            summarize(self.verify, [dict(self.full, samples=self.full['samples'][:-1]), *runs[1:]])

    def test_nearest_rank_excludes_warmup_and_preserves_pair_direction(self):
        faster = dict(self.partial, samples=[dict(row, wall_ns=89) for row in self.partial['samples']])
        runs = [self.full, faster, self.partial, self.full] * 3
        report = summarize(self.verify, runs)
        json.dumps(report, allow_nan=False)
        self.assertEqual([p['mode'] for p in report['processes']], list(ABBA) * 3)
        metrics = report['processes'][1]['metrics']
        self.assertEqual([metrics[f'gpu_p{p}_ns'] for p in (50, 95, 99)], [600, 1140, 1188])
        self.assertEqual(metrics['sampled_peak_local_bytes'], 1319)
        self.assertEqual(metrics['long_interval_ratio'], 1 / 1200)
        self.assertAlmostEqual(metrics['area_ratio'], (57 * 151 + 3 * 367) * 103 / (60 * 960 * 540))
        self.assertEqual(metrics['map_bytes'], 64 * 1200)
        self.assertEqual(report['modes']['partial']['wall_p50_ns']['mad'], 0.5)
        paired = report['paired']['metrics']
        self.assertEqual(paired['wall_p50_ns']['deltas'], [-1, 0] * 3)
        self.assertEqual(paired['wall_p50_ns']['equal'], 3)
        self.assertEqual(paired['area_ratio']['partial_lower'], 6)
        self.assertAlmostEqual(paired['area_ratio']['median_change_pct'], (metrics['area_ratio'] - 1) * 100)
        self.assertIsNone(paired['copies']['median_change_pct'])


if __name__ == '__main__':
    unittest.main()
