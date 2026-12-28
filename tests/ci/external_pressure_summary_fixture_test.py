"""Pressure summary statistics over synthetic processes, no GPU access."""
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from external_pressure_samples_fixture_test import fixture
from scripts.dev.external_pressure_samples import parse
from scripts.dev.external_pressure_summary import summarize


def process(mode='inline', host=10000, *, backend='vulkan', surface='win32', software=False):
    log = fixture(backend, surface, mode, int(software))
    run = parse(log, backend, surface, mode, allow_software=software)
    for row in run['samples']:
        row['host_ns'] = host
    return run


class PressureSummary(unittest.TestCase):
    def test_nearest_rank_per_process_and_per_frame(self):
        run = process()
        for i, row in enumerate(run['samples'], 1):
            row['host_ns'] += i
            row['ui_ns'] = [1000 + (i - 1) * 4 + j for j in range(1, 5)]
        report = summarize([run])
        self.assertIsNone(report['paired'])
        self.assertEqual(list(report['modes']), ['inline'])
        actual = report['processes'][0]['metrics']
        self.assertEqual([actual[f'host_{k}_ns'] for k in ('p50', 'p95', 'p99', 'max')],
                         [10150, 10285, 10297, 10300])
        self.assertEqual([actual[f'ui_{k}_ns'] for k in ('p50', 'p95', 'p99', 'max')],
                         [1600, 2140, 2188, 2200])
        self.assertEqual([actual[f'ui_{j}_p95_ns'] for j in range(1, 5)], [2137, 2138, 2139, 2140])
        self.assertEqual((actual['submit_p50_ns'], actual['present_p95_ns']), (20, 700))
        self.assertEqual((actual['producer_max_ns'], actual['ready_p99_ns']), (1000, 1000))
        self.assertEqual(actual['long_frames'], 0)
        json.dumps(report, allow_nan=False)

    def test_long_frames_count_ui_only_and_separate_memory_after_destruction(self):
        run = process('queue', host=100_000_000)
        run['samples'][0]['ui_ns'] = [16_667_000, 16_667_001, 16_666_999, 25_000_000]
        run['memory'][-1]['handles'] = 1
        run['memory'][1]['local_usage_bytes'] = None
        proc = summarize([run])['processes'][0]
        self.assertEqual(proc['metrics']['long_frames'], 2)
        drained, closed = (proc['memory'][stage] for stage in ('drained', 'closed'))
        self.assertEqual((drained['samples'], closed['samples']), (13, 1))
        self.assertEqual((drained['handles']['min'], closed['handles']['last']), (5, 1))
        self.assertEqual(drained['local_usage_bytes'], dict(available=12, min=0, max=0, first=0, last=0))
        self.assertEqual(closed['local_usage_bytes'], dict(available=0, min=None, max=None, first=None, last=None))
        self.assertIsNone(drained['non_local_usage_bytes']['max'])

    def test_interleaved_process_medians_pair_wins_and_zero_baselines(self):
        runs = [process('inline', 10000), process('queue', 8000), process('queue', 22000), process('inline', 20000)]
        report = summarize(runs * 3)
        mode = report['modes']['inline']
        self.assertEqual(mode['runs'], 6)
        self.assertEqual(mode['metrics']['host_p50_ns'], dict(median=15000, min=10000, max=20000))
        self.assertEqual(report['paired']['pairs'], 6)
        self.assertEqual(report['paired']['modes'], ['inline', 'queue'])
        result = report['paired']['metrics']
        self.assertEqual(result['host_p95_ns']['medians'], [15000, 15000])
        self.assertEqual(result['host_p95_ns']['wins'], 3)
        self.assertAlmostEqual(result['host_p95_ns']['median_change'], -5)
        self.assertIsNone(result['long_frames']['median_change'])
        self.assertEqual(result['long_frames']['wins'], 0)
        runs[-1]['samples'][0].update(host_ns=20_000_000, ui_ns=[17_000_000, 800, 900, 1000])
        mixed = summarize(runs)['paired']['metrics']['long_frames']
        self.assertIsNone(mixed['median_change'])
        self.assertEqual(mixed['wins'], 1)

    def test_queue_reuse_pairs_are_ordered_and_isolated(self):
        q, r = process('queue', 12000, backend='dx12'), process('reuse', 9000, backend='dx12')
        block = [q, r, process('reuse', 22000, backend='dx12'), process('queue', 20000, backend='dx12')]
        paired = summarize(block * 2)['paired']
        self.assertEqual((paired['pairs'], paired['modes']), (4, ['queue', 'reuse']))
        host = paired['metrics']['host_p50_ns']
        self.assertEqual((host['medians'], host['wins']), ([16000, 15500], 2))
        self.assertAlmostEqual(host['median_change'], -7.5)
        a = process('inline', backend='dx12')
        for bad in ([q, r], [q, r, q, r], [r, q, q, r], [a, r, r, a], block + [a, q, q, a],
                    [process('queue'), r, r, q], [dict(r, software=True)], [dict(r, backend='vulkan')],
                    [dict(r, memory=process('queue', surface='x11')['memory'])]):
            with self.assertRaises(ValueError):
                summarize(bad)
        r['samples'][-1]['blocked'] = 0
        with self.assertRaises(ValueError):
            summarize([r])

    def test_mixed_devices_or_unbalanced_pairs_rejected(self):
        a, b = process(), process('queue')
        for bad in ([], [a, b], [a, b, a, b], [b, a, a, b], [a, b, b, a, a],
                    [a, dict(b, adapter='Wrong GPU')], [a, dict(a, software=True)],
                    [a, dict(a, width=660, height=450)], [dict(a, mode='queue')],
                    [dict(a, samples=a['samples'][:-1])], [dict(b, memory=b['memory'][:-1])]):
            with self.assertRaises(ValueError):
                summarize(bad)
        for row in b['memory']:
            row['luid'] = 10
        with self.assertRaises(ValueError):
            summarize([a, b, b, a])
        for run in (a, b):
            for row in run['memory']:
                row['luid'] = None
        self.assertIsNone(summarize([a, a])['luid'])
        with self.assertRaises(ValueError):
            summarize([a, b, b, a])

    def test_linux_supported_without_dxgi(self):
        a, b = process(surface='wayland'), process('queue', surface='wayland')
        self.assertEqual(summarize([a, b, b, a])['paired']['pairs'], 2)
        software = process(surface='x11', software=True)
        report = summarize([software])
        self.assertTrue(report['software'])
        self.assertEqual(report['processes'][0]['memory']['closed']['fds']['last'], 12)
        with self.assertRaises(ValueError):
            summarize([a, software])


if __name__ == '__main__':
    unittest.main()
