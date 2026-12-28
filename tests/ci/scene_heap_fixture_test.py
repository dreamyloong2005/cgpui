"""Offline Linux --heap-probe stdout/diagnostic pairs."""
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from scene_watermarks_fixture_test import cycles, pressure
from scripts.dev.scene_heap import summarize


def linux():
    lines = []
    for line in cycles().splitlines():
        if line.startswith('scene3d.dxgi'):
            continue
        if line.startswith('scene3d.process'):
            line = line.partition('platform=')[0] + 'platform=linux rss_bytes=8192 rss_anon_bytes=4096 fds=7'
        lines.append(line.replace('backend=dx12', 'backend=vulkan'))
    return '\n'.join(lines)


def heap():
    def record(stage, cycle, kib):
        return (f'scene3d.heap stage={stage} cycle={cycle} rss_bytes={kib * 1024} '
                f'rss_anon_bytes={(kib - 4) * 1024} arena_bytes=8192 '
                'uordblks_bytes=2048 fordblks_bytes=6144 hblkhd_bytes=0')
    closed = [record('closed', cycle, cycle + 7) for cycle in range(1, 101)]
    return '\n'.join(closed + [record('before_trim', 100, 106), record('after_trim', 100, 8) + ' trim_result=1'])


class HeapTest(unittest.TestCase):
    def test_two_independent_rss_sources_and_signed_changes(self):
        report = summarize(linux(), heap())
        self.assertEqual(report['retired'], dict(color=100, depth=100, atlas=100))
        self.assertEqual(report['first_closed']['rss_bytes'], 8192)
        self.assertEqual(report['last_closed']['rss_anon_bytes'], 103 * 1024)
        self.assertEqual(report['closed_delta']['rss_bytes'], 99 * 1024)
        self.assertEqual(report['idle_delta']['rss_bytes'], -1024)
        self.assertEqual(report['trim_delta']['rss_anon_bytes'], -98 * 1024)
        self.assertEqual(report['trim_delta']['fordblks_bytes'], 0)
        self.assertEqual(report['trim_result'], 1)
        self.assertEqual(report['rss_comparison']['samples'], 101)
        self.assertEqual(report['rss_comparison']['rss_bytes'], dict(different=100, max_abs_delta=99 * 1024))

    def test_zero_result_is_valid_and_rss_may_increase(self):
        rows = heap().splitlines()
        rows[-1] = rows[-3].replace('stage=closed', 'stage=after_trim') + ' trim_result=0'
        report = summarize(linux(), '\n'.join(rows))
        self.assertEqual(report['trim_result'], 0)
        self.assertEqual(report['trim_delta']['rss_bytes'], 1024)

    def test_requires_complete_linux_cycles_stdout(self):
        for log in (cycles(), pressure(), linux().replace('color_retired=1', 'color_retired=2', 1),
                    linux().replace('retirement=ok', 'retirement=failed')):
            with self.assertRaises(ValueError):
                summarize(log, heap())

    def test_missing_extra_or_reordered_rows(self):
        rows = heap().splitlines()
        for bad in ([], rows[1:], rows[:-1], rows + ['other'], rows[:5] + rows[4:5] + rows[6:],
                    rows[:-2] + rows[-2:][::-1], rows[:7] + [''] + rows[8:]):
            with self.assertRaises(ValueError):
                summarize(linux(), '\n'.join(bad))

    def test_reject_invalid_heap_fields(self):
        for old, new in (
                ('cycle=10 ', 'cycle=9 '), ('before_trim cycle=100', 'before_trim cycle=99'),
                ('scene3d.heap', 'scene3d.process'), ('trim_result=1', ''), ('trim_result=1', 'trim_result=2'),
                ('rss_anon_bytes=4096', 'rss_anon_bytes=9216'), ('rss_bytes=8192', 'rss_bytes=8193'),
                ('arena_bytes=8192', 'arena_bytes=8193'), ('hblkhd_bytes=0', 'hblkhd_bytes=-1'),
                ('hblkhd_bytes=0', 'hblkhd_bytes=18446744073709551616'), ('hblkhd_bytes=0', ''),
                ('hblkhd_bytes=0', 'hblkhd_bytes=0 hblkhd_bytes=1'), ('hblkhd_bytes=0', 'hblkhd_bytes=0 bad=1'),
                ('hblkhd_bytes=0', 'hblkhd_bytes=0 trim_result=1')):
            with self.subTest(old=old, new=new):
                self.assertIn(old, heap())
                with self.assertRaises(ValueError):
                    summarize(linux(), heap().replace(old, new, 1))

    def test_cli_multiple_pairs_or_no_output_on_error(self):
        with TemporaryDirectory() as tmp:
            log, a, b = (Path(tmp) / name for name in ('cycles.log', 'a.heap', 'b.heap'))
            log.write_text(linux(), encoding='utf-8-sig')
            a.write_text(heap(), encoding='utf-8')
            b.write_text(heap().replace('trim_result=1', 'trim_result=0'), encoding='utf-8-sig')
            cmd = [sys.executable, '-B', str(ROOT / 'scripts/dev/scene_heap.py'), log, a, log, b]
            reports = json.loads(subprocess.check_output(cmd, timeout=10))
            self.assertEqual([r['trim_result'] for r in reports], [1, 0])
            b.write_text('incomplete', encoding='utf-8')
            for args in (cmd, cmd[:-1]):
                result = subprocess.run(args, capture_output=True, timeout=10)
                self.assertNotEqual(result.returncode, 0)
                self.assertFalse(result.stdout)


if __name__ == '__main__':
    unittest.main()
