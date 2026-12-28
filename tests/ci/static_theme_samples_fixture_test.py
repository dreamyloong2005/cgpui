"""Synthetic callback records only. No native launch, hardware or timing claims."""
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.dev.static_theme_samples import ORDER, parse, summarize
from scripts.dev.static_theme_admission import describe


def fixture(mode, observed=0):
    lines = [f'theme.begin mode={mode} backend=dx12 software=0 vendor=4318 luid=123 adapter=4750552031 '
             f'width=400 height=240 scale_milli=1500 nodes=1001 warmup=120 frames=1200 observed={observed}']
    elapsed = 0
    for i in range(1321):
        k = i - 120 if i > 120 else 10000
        dark = i % 2 if mode == 'alternate' else 0
        elapsed += 100000 if not i else 16_670_000 + k - 1199
        stages = f' render_ns={k} layout_ns=0 paint_ns=19 forward_ns=50000000' if observed else ''
        lines.append(f'theme.frame i={i} dark={dark} elapsed_ns={elapsed} calls={k} bytes={10 * k} '
                     f'commands=8 backend_ns={2000 + k} submit_ns=100 uploads={3 * dark} draws=3 '
                     f'attempts={3 if i in (0, 120, 121) else 1}{stages}')
    return '\n'.join([*lines, 'theme.end frames=1321', ''])


class StaticThemeSamples(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.a = parse(fixture('stable'), 'stable')
        cls.b = parse(fixture('alternate'), 'alternate')
        cls.block = [cls.a, cls.b, cls.b, cls.a]

    def test_log_envelope_and_order(self):
        text = fixture('stable')
        self.assertEqual(parse('hello\n' + text.replace('\n', '\r\n') + 'done\n', 'stable'), self.a)
        for mode in ('alternate', 'bad'):
            with self.assertRaises(ValueError):
                parse(text, mode)
        rows = text.splitlines()
        for index in (0, 1, 121, 122, 1321, 1322):
            for count in (0, 2):
                with self.subTest(index=index, count=count), self.assertRaises(ValueError):
                    parse('\n'.join(rows[:index] + [rows[index]] * count + rows[index + 1:]), 'stable')
        rows[121], rows[122] = rows[122], rows[121]
        for bad in (None, '', '\n'.join(rows), text + ' theme.extra', text + text,
                    text.replace('i=1 dark=0', 'i=1 dark=1'), text.replace('observed=0', 'observed=1')):
            with self.assertRaises(ValueError):
                parse(bad, 'stable')

    def test_protocol_fields_and_phases(self):
        text = fixture('alternate', 1)
        for old, new in (
                ('backend=dx12', 'backend=gl'), ('software=0', 'software=2'), ('adapter=4750552031', 'adapter=123'),
                ('adapter=4750552031', 'adapter=HH'),
                ('luid=123', 'luid=123 luid=123'), ('vendor=4318', f'vendor={2**32}'),
                ('width=400', 'width=401'), ('height=240', 'height=0'), ('scale_milli=1500', 'scale_milli=0'),
                ('nodes=1001', 'nodes=1000'), ('warmup=120', 'warmup=121'), ('frames=1200', 'frames=1201'),
                ('observed=1', 'observed=0'), ('observed=1', 'observed=2'), (' forward_ns=50000000', ''),
                ('layout_ns=0', 'layout_ns=-1'), ('paint_ns=19', 'paint_ns=19 paint_ns=19'),
                ('i=0', 'i=00'), ('i=1 dark=1', 'i=1 dark=0'), ('i=122 dark=0', 'i=122 dark=1'),
                ('i=1320 ', 'i=1319 '), ('elapsed_ns=100000 ', 'elapsed_ns=0 '), ('draws=3', 'draws=0'),
                ('calls=10000', 'calls=４'), ('bytes=100000', 'bytes=1.5'), ('commands=8', 'commands=0'),
                ('attempts=3', 'attempts=0'), ('attempts=3', f'attempts={2**32}'),
                ('submit_ns=100', 'submit_ns=12001'), ('uploads=0', 'uploads=0 gpu_ns=0'),
                ('theme.end frames=1321', 'theme.end frames=1320')):
            self.assertIn(old, text)
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                parse(text.replace(old, new, 1), 'alternate')

    def test_identity_order_and_revalidation(self):
        runs = self.block * 3
        self.assertEqual(summarize(self.block * 15)['paired']['pairs'], 30)
        for bad in (runs[:-4], runs[:-1], runs + runs[:2], self.block * 16, [self.a, self.b] * 6):
            with self.assertRaises(ValueError):
                summarize(bad)
        for field, value in (('backend', 'metal'), ('vendor', 0), ('luid', 0), ('adapter', '4750552032'),
                             ('software', 1), ('scale_milli', 1000)):
            with self.subTest(field=field), self.assertRaises(ValueError):
                summarize([dict(self.a, **{field: value}), *runs[1:]])
        rows = self.a['samples']
        observed = parse(fixture('stable', 1), 'stable')
        for bad in (observed, dict(self.a, samples=rows[:-1]), dict(self.a, observed=False),
                    dict(self.a, samples=[*rows[:-1], dict(rows[-1], elapsed_ns=rows[-2]['elapsed_ns'])]),
                    dict(self.a, samples=[*rows[:-1], dict(rows[-1], calls=True)])):
            with self.assertRaises(ValueError):
                summarize([bad, *runs[1:]])

    def test_intervals_before_parity_and_no_warmup(self):
        report = summarize(self.block * 3)
        json.dumps(report, allow_nan=False)
        self.assertEqual([p['mode'] for p in report['processes']], list(ORDER) * 3)
        p = report['processes'][1]
        self.assertEqual((p['first_frame_ns'], p['first_frame_calls'], p['first_frame_bytes']), (100000, 10000, 100000))
        whole, odd, even = (p['metrics'][name] for name in ('all', 'odd', 'even'))
        self.assertEqual([r['frames'] for r in (whole, odd, even)], [1200, 600, 600])
        self.assertEqual([r['dark_frames'] for r in (whole, odd, even)], [600, 600, 0])
        self.assertEqual([r['long_interval_ratio'] for r in (whole, odd, even)], [1 / 1200, 0, 1 / 600])
        self.assertEqual([r['interval_p50_ns'] for r in (odd, even)], [16_669_400, 16_669_401])
        self.assertEqual([whole[f'calls_p{p}'] for p in (50, 95, 99)], [600, 1140, 1188])
        self.assertEqual(whole['bytes_total'], 1200 * 1201 * 5)
        self.assertEqual(p['first_frame_attempts'], 3)
        self.assertEqual((whole['attempts_total'], odd['retried_frames'], even['retried_frames']), (1202, 1, 0))
        self.assertEqual(whole['backend_p95_ns'], 3140)
        self.assertEqual(odd['submit_p99_ns'], 100)
        self.assertEqual(odd['uploads_total'], 1800)
        self.assertEqual(even['draws_total'], 1800)
        self.assertNotIn('render_p50_ns', whole)

    def test_observation_and_pair_direction(self):
        def run(mode, extra):
            text = fixture(mode, 1).replace('dx12', 'vulkan').replace('software=0', 'software=1')
            return parse(text.replace('draws=3', f'draws={3 + extra}'), mode)
        report = summarize([run(m, d) for m, d in zip(ORDER, (0, 2, 0, 1))] * 3)
        self.assertEqual(report['identity']['software'], 1)
        self.assertEqual(report['identity']['observed'], 1)
        stats = report['modes']['stable']['odd']
        self.assertEqual(stats['dark_frames']['max'], 0)
        self.assertEqual(stats['render_p50_ns']['median'], 599)
        self.assertEqual(stats['layout_p99_ns']['min'], 0)
        self.assertEqual(stats['paint_p95_ns']['max'], 19)
        self.assertEqual(stats['forward_p50_ns']['median'], 50000000)
        paired = report['paired']['metrics']['all']
        self.assertEqual(paired['draws_p50']['deltas'], [2, -1] * 3)
        self.assertEqual(paired['draws_p50']['delta']['mad'], 1.5)
        self.assertIsNone(paired['uploads_total']['median_change_pct'])
        metal = fixture('stable').replace('dx12', 'metal').replace('luid=123', 'luid=0')
        self.assertEqual(parse(metal, 'stable')['adapter'], '4750552031')
        self.assertEqual(report['identity']['adapter_name'], 'GPU 1')

    def test_admission_differences_are_within_process_and_workload(self):
        def retries(run, which):
            return dict(run, samples=[dict(row, attempts=2) if row['i'] - 120 in which else row
                                      for row in run['samples']])
        first = retries(self.a, {2, 1198})
        last = retries(self.a, {1200})
        variable = retries(self.b, {1200})  # Alternating upload traffic.
        block = [first, variable, self.b, last]
        summarize(block * 3)
        report = describe(block * 3)
        a, b, _, d = report['processes'][:4]
        self.assertEqual(a['more']['median']['interval_ns'], 16_670_000 + 1 - 1199)
        self.assertEqual(a['two']['frames'], 2)
        self.assertEqual(a['one']['frames'], 1197)
        self.assertEqual(a['two_minus_one'], dict(calls=-1, bytes=-10, interval_ns=-1))
        self.assertEqual(d['two_minus_one']['calls'], 599.5)
        self.assertTrue(b['work_variation'])
        self.assertIsNone(b['two_minus_one'])
        self.assertEqual(report['modes']['alternate']['matched'], 0)
        stable = report['modes']['stable']
        self.assertEqual(stable['matched'], 6)
        self.assertEqual(stable['median_two_minus_one']['calls'], 299.25)


if __name__ == '__main__':
    unittest.main()
