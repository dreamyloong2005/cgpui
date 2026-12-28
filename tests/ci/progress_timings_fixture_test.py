"""Two-window reload latency: ordered presentations, not ordered durations."""
import unittest

from progress_timings import audit_timings


def transcript(revision=4):
    lines = [f'baseline revision={revision} frame=15 other_frame=17 trace=off']
    # A permutation of 1000..1049 us; both windows may present intermediate frames.
    for i in range(1, 51):
        lines.append(f'sample={i} revision={revision+i} us={1000+(i*17)%50} '
                     f'frame={15+i*2} other_frame={17+i*3}')
    lines.append('two-window observed p50_us=1024 p95_us=1047')
    return lines


class ProgressTimingTests(unittest.TestCase):
    def test_percentiles_use_sorted_durations_not_save_order(self):
        for revision in (4, 5):
            result = audit_timings(transcript(revision), revision)
            self.assertEqual(result['p50_us'], 1024)
            self.assertEqual(result['p95_us'], 1047)
            self.assertIsInstance(result['samples'], list)
            self.assertEqual(len(result['samples']), 50)

    def reject_change(self, index, old, new):
        lines = transcript()
        self.assertIn(old, lines[index])
        lines[index] = lines[index].replace(old, new)
        with self.subTest(index=index, replacement=new), self.assertRaises(ValueError):
            audit_timings(lines, 4)

    def test_baseline_must_match_deletion_with_trace_off(self):
        with self.assertRaises(ValueError):
            audit_timings(transcript(5), 4)
        for old, new in [('trace=off', 'trace=on'), ('frame=15', 'frame=0'), ('other_frame=17', 'other_frame=0')]:
            self.reject_change(0, old, new)

    def test_both_frames_advance_from_baseline_and_previous_sample(self):
        for i in (1, 24, 50):
            for field, start, stride in [(' frame=', 15, 2), (' other_frame=', 17, 3)]:
                value = start + i * stride
                for stale in (0, value - stride, value - stride - 1):
                    self.reject_change(i, field + str(value), field + str(stale))

    def test_sequence_and_revision_must_be_contiguous(self):
        for i in (1, 23, 50):
            for field, value in [('sample=', i), ('revision=', i+4)]:
                for delta in (-1, 1):
                    self.reject_change(i, field + str(value), field + str(value + delta))

    def test_complete_run_with_one_baseline_and_one_summary(self):
        lines = transcript()
        for bad in [[], lines[1:], lines[:-1], lines[:8] + lines[9:], lines[:8] + lines[7:],
                    lines[:8] + [lines[9], lines[8]] + lines[10:], lines + lines[-1:], lines + ['noise']]:
            with self.subTest(count=len(bad)), self.assertRaises(ValueError):
                audit_timings(bad, 4)

    def test_timings_are_positive_integer_microseconds(self):
        for value in ('0', '-1', '1.5', 'NaN'):
            self.reject_change(1, 'us=1017', 'us=' + value)

    def test_summary_is_independently_recomputed(self):
        for old, new in [('1024', '1025'), ('1047', '1046'), ('p95_us=', 'p90_us=')]:
            self.reject_change(-1, old, new)


if __name__ == '__main__':
    unittest.main()
