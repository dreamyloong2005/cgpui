"""Validate offline pressure accounting without exercising a GPU or starting a server."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
from map_pressure_report import check


def fixture():
    return """scene3d.process stage=map-start cycle=0 platform=linux rss_bytes=9000 rss_anon_bytes=5000 fds=4
scene3d.process stage=map-live cycle=1 platform=linux rss_bytes=30000000 rss_anon_bytes=16000000 fds=5
map.route batch=1 steps=16 started=352 stale=32 resident=8388608 evicted=288 hits=192 uploads=96 tasks=0 groups=1 stale_bytes=262144 wakeups=16 peak_queued=16 peak_active=2
scene3d.process stage=map-live cycle=2 platform=linux rss_bytes=29000000 rss_anon_bytes=15000000 fds=4
map.route batch=2 steps=32 started=704 stale=64 resident=8388608 evicted=608 hits=384 uploads=192 tasks=0 groups=1 stale_bytes=524288 wakeups=32 peak_queued=16 peak_active=2
scene3d.process stage=map-closed cycle=2 platform=linux rss_bytes=10000 rss_anon_bytes=6000 fds=4
map.pressure batches=2 worker_jobs=706 tasks=0 groups=0 provider=released gpu=0 dispose_us=5.6 close_to_idle_us=8.2 elapsed_ms=17.5""".splitlines()


class PressureReport(unittest.TestCase):
    def test_sample_ranges(self):
        lines = fixture()
        result = check(lines)
        self.assertEqual(result['median_window'], 1)
        self.assertEqual(result['samples']['fds']['maximum'], 5)
        self.assertEqual(result['samples']['rss_anon_bytes']['last_median'], 15000000)
        self.assertEqual(result['route']['uploads'], 192)
        for platform, names in [('windows', ['working_set_bytes', 'private_commit_bytes', 'handles']),
                                ('macos', ['resident_bytes', 'physical_footprint_bytes', None])]:
            text = '\n'.join(lines).replace('linux', platform)
            for old, new in zip(('rss_bytes', 'rss_anon_bytes', 'fds'), names):
                if new:
                    text = text.replace(old, new)
                else:
                    text = text.replace(' fds=4', '').replace(' fds=5', '')
            self.assertEqual(check(text.splitlines())['platform'], platform)

    def test_reject_mixed_or_inconsistent_samples(self):
        for before, after in [
            ('platform=linux', 'platform=macos'), ('cycle=1', 'cycle=2'),
            ('tasks=0', 'tasks=1'), ('groups=0', 'groups=1'), ('uploads=96', 'uploads=97'),
            ('resident=8388608', 'resident=8388609'), ('hits=384', 'hits=384 hits=384'),
            ('stale_bytes=524288', 'stale_bytes=0'), ('stale_bytes=524288', 'stale_bytes=262145'),
            ('stale_bytes=524288', 'stale_bytes=8912896'), ('peak_active=2', 'peak_active=3'),
            ('worker_jobs=706', 'worker_jobs=704'), ('provider=released', 'provider=retained'),
            ('gpu=0', 'gpu=1'), ('elapsed_ms=17.5', 'elapsed_ms=nan'), ('dispose_us=5.6', 'dispose_us=9'),
        ]:
            with self.subTest(before=before), self.assertRaises(ValueError):
                check('\n'.join(fixture()).replace(before, after, 1).splitlines())

    def test_reject_partial_or_duplicated_logs(self):
        lines = fixture()
        for bad in [[], lines[:-1], lines[:3] + lines[-2:], lines + lines, lines[:-1] + ['']]:
            with self.assertRaises(ValueError):
                check(bad)


if __name__ == '__main__':
    unittest.main()
