"""Synthetic retention logs only, without starting a renderer."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from external_pressure_samples_fixture_test import fixture
from scripts.dev import external_pressure_retention as retention

WINDOWS = ('dx12', 'win32', 'reuse')
LINUX = ('vulkan', 'x11', 'queue')


def heap(stage, index, value):
    return (f'scene3d.heap stage={stage} cycle={index} rss_bytes=16384 rss_anon_bytes={value * 1024} '
            f'arena_bytes=8192 uordblks_bytes={value * 128} fordblks_bytes={8192 - value * 128} hblkhd_bytes=0')


def log_for(args, software=0):
    lines = fixture(*args, software=software).splitlines()
    windows = args[1] == 'win32'
    end = -2 if windows else -1
    output = [lines[0]]
    for i in range(1, 7):
        output.append(f'retention.batch index={i}')
        for row in lines[1:end]:
            if 'stage=drained cycle=300 ' in row:
                row = row.replace('handles=5', f'handles={5 + i}').replace('fds=12', f'fds={12 + i}')
            output.append(row)
        if not windows:
            output.append(heap('drained', i, i))
    output.extend(lines[end:])
    if not windows:
        output.append(heap('closed', 6, 2))
    return '\n'.join([*output, 'retention.end batches=6', ''])


class Retention(unittest.TestCase):
    def test_windows_drained_ends_and_closed(self):
        report = retention.summarize(log_for(WINDOWS).replace('\n', '\r\n'), *WINDOWS)
        self.assertEqual((report['adapter'], report['mode'], report['luid']), ('Example GPU', 'reuse', 9))
        self.assertEqual([b['index'] for b in report['batches']], list(range(1, 7)))
        self.assertEqual(report['batches'][0]['first_drained']['handles'], 5)
        self.assertEqual(report['batches'][5]['last_drained']['handles'], 11)
        self.assertEqual(report['drained_ends']['handles'], dict(available=6, first=6, last=11, min=6, max=11))
        self.assertEqual(report['drained_delta']['handles'], 5)
        self.assertEqual([d['handles'] for d in report['consecutive_deltas']], [1] * 5)
        self.assertEqual(report['closed']['handles'], 5)
        self.assertEqual(report['closed_delta']['handles'], -6)
        self.assertEqual(report['drained_delta']['local_usage_bytes'], 0)
        self.assertIsNone(report['closed_delta']['local_usage_bytes'])
        self.assertIsNone(report['drained_delta']['non_local_usage_bytes'])
        self.assertNotIn('heap', report)
        self.assertNotIn('_ns', json.dumps(report))

    def test_linux_heap_and_process_are_separate(self):
        report = retention.summarize(log_for(LINUX), *LINUX)
        self.assertEqual(report['drained_delta']['fds'], 5)
        self.assertEqual(report['drained_delta']['rss_anon_bytes'], 0)
        data = report['heap']
        self.assertEqual([r['uordblks_bytes'] for r in data['drained']], [128 * n for n in range(1, 7)])
        self.assertEqual(data['drained_delta']['rss_anon_bytes'], 5120)
        self.assertEqual(data['drained_delta']['uordblks_bytes'], 640)
        self.assertEqual(data['closed']['rss_anon_bytes'], 2048)
        self.assertEqual(data['closed_delta']['uordblks_bytes'], -512)
        self.assertEqual(data['closed_delta']['rss_anon_bytes'], -4096)

    def test_reject_raw_incomplete_reordered_or_extra_records(self):
        for args in (WINDOWS, LINUX):
            log = log_for(args)
            for bad in (fixture(*args), log + '\n', log + 'warning\n', log.split('retention.end')[0],
                        log.replace('index=2', 'index=3'), log.replace('index=6', 'index=1'),
                        log.replace('batches=6', 'batches=5'), log.replace('polls=900 ', 'polls=1 ', 1),
                        log.replace('retention.end', 'retention.batch index=7\nretention.end'),
                        log.replace('stage=closed cycle=300', 'stage=closed cycle=6', 1)):
                with self.assertRaises(ValueError):
                    retention.summarize(bad, *args)

    def test_wrong_luid_or_bad_late_batch(self):
        log = log_for(WINDOWS)
        start, middle = log.split('retention.batch index=5')
        batch, end = middle.split('retention.batch index=6')
        for old, new in (('luid=9', 'luid=10'), ('generation=1', 'generation=2'), ('blocked=1', 'blocked=0'),
                         ('retired=300', 'retired=299'), ('frame=197', 'frame=12')):
            bad = start + 'retention.batch index=5' + batch.replace(old, new) + 'retention.batch index=6' + end
            with self.assertRaises(ValueError):
                retention.summarize(bad, *WINDOWS)
        with self.assertRaises(ValueError):
            retention.summarize(log, 'dx12', 'win32', 'queue')
        missing = '\n'.join(line.split(' luid=')[0] + ' sample=unavailable reason=missing_luid'
                            if line.startswith('scene3d.dxgi ') else line for line in log.splitlines())
        with self.assertRaises(ValueError):
            retention.summarize(missing, *WINDOWS)
        with self.assertRaises(ValueError):
            retention.summarize(log.replace('index=3\n', 'index=3\n' + log.splitlines()[0] + '\n'), *WINDOWS)

    def test_linux_missing_heap_or_wrong_accounting(self):
        log = log_for(LINUX)
        for old, new in ((heap('drained', 5, 5) + '\n', ''), ('arena_bytes=8192', 'arena_bytes=9000'),
                         ('heap stage=closed cycle=6', 'heap stage=closed cycle=300'),
                         ('rss_anon_bytes=2048', 'rss_anon_bytes=2049'), (heap('closed', 6, 2) + '\n', '')):
            with self.assertRaises(ValueError):
                retention.summarize(log.replace(old, new, 1), *LINUX)

    def test_cli_software_opt_in(self):
        args = ('vulkan', 'wayland', 'inline')
        with TemporaryDirectory() as folder, redirect_stdout(StringIO()) as out, redirect_stderr(StringIO()):
            path = Path(folder) / 'retention.log'
            path.write_text(log_for(args, software=1), encoding='utf-8')
            with self.assertRaises(SystemExit):
                retention.main([str(path), *args])
            self.assertEqual(out.getvalue(), '')
            retention.main([str(path), *args, '--allow-software'])
            self.assertTrue(json.loads(out.getvalue())['software'])


if __name__ == '__main__':
    unittest.main()
