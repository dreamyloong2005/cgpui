"""Synthetic common-clock timing arithmetic only; no physical evidence."""
from fractions import Fraction
from math import ceil, floor
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
from physical_progress.timing import summarize


def observed(ticks):
    return dict(status='observed', delta_ticks=ticks)


class ProgressTimingTests(unittest.TestCase):
    def test_quantization_and_residual_skew(self):
        rows = [observed(0), dict(status='failed'), observed(3), dict(status='dropped')]
        result = summarize(rows, sample_hz=240, clock_error_ppm=1000, skew_us=15)
        self.assertEqual(result['samples'], [
            dict(estimate_us=0, lower_us=0, upper_us=4186),
            None,
            dict(estimate_us=12500, lower_us=8310, upper_us=16699),
            None,
        ])
        self.assertIsNone(result['percentiles'])

    def test_outward_rounding_even_beyond_float_precision(self):
        for hz, ppm, skew in [(1, 999999, 1000000), (2000000, 0, 0), (10000000, 13, 1)]:
            for ticks in (0, 1, 2, 13, 2**60 + 7):
                with self.subTest(hz=hz, ticks=ticks):
                    t = summarize([observed(ticks)], sample_hz=hz, clock_error_ppm=ppm, skew_us=skew)
                    period = Fraction(1000000, hz)
                    error = Fraction(ppm, 1000000)
                    low = (ticks - 1) * period / (1 + error) - skew
                    high = (ticks + 1) * period / (1 - error) + skew
                    self.assertEqual(t['samples'][0], dict(
                        estimate_us=floor(ticks * period + Fraction(1, 2)),
                        lower_us=max(0, floor(low)), upper_us=ceil(high)))

    def test_nearest_rank_only_after_fifty_observed(self):
        clock = dict(sample_hz=1000, clock_error_ppm=0, skew_us=0)
        rows = [dict(status='dropped'), dict(status='failed', delta_ticks=1000)]
        rows.extend(observed(i) for i in range(49, 0, -1))
        self.assertIsNone(summarize(rows, **clock)['percentiles'])
        for n, p50, p95 in [(50, 25, 48), (51, 26, 49)]:
            rows.append(observed(n))
            result = summarize(rows, **clock)
            for name, rank in [('p50', p50), ('p95', p95)]:
                self.assertEqual(result['percentiles'][name],
                                 dict(estimate_us=1000 * rank, lower_us=1000 * (rank - 1),
                                      upper_us=1000 * (rank + 1)))
        slow = [observed(7)] * 47 + [observed(9000)] * 3
        self.assertEqual(summarize(slow, **clock)['percentiles']['p95']['estimate_us'], 9000000)

    def test_reject_malformed_observations_and_timebase(self):
        clock = dict(sample_hz=1000, clock_error_ppm=1, skew_us=2)
        for bad in (None, {}, [None], [{}], [dict(status='observed')], [dict(status='other')],
                    [observed(-1)], [observed(True)], [observed(1.0)]):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                summarize(bad, **clock)
        for field, bounds in [('sample_hz', (0, 10000001)), ('clock_error_ppm', (-1, 1000000)),
                              ('skew_us', (-1, 1000001))]:
            for bad in (*bounds, 1.0, True, None):
                with self.subTest(field=field, bad=bad), self.assertRaises(ValueError):
                    summarize([], **{**clock, field: bad})


if __name__ == '__main__':
    unittest.main()
