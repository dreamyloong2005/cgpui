"""Device-independent pressure and cycles log fixtures for the desktop CI jobs."""
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from scripts.dev.scene_watermarks import summarize


def images(label, count, atlas, live):
    return (f'scene3d.images {label} color_created={count} color_retired={count - live} '
            f'depth_created={count} depth_retired={count - live} '
            f'atlas_created={atlas} atlas_retired={atlas - live} ok=1')


def pressure(metal=False):
    lines = ['adapter=Test GPU software=1 generation=7 backend=' + ('2' if metal else '1')]
    for stage, cycle, batches, rss in (
            ('initial', 0, 0, 1), ('live', 0, 1, 1000), ('warm', 0, 1, 10),
            ('live', 1, 2, 70), ('empty', 1, 2, 30), ('live', 2, 3, 60),
            ('empty', 2, 3, 20), ('live', 3, 4, 80), ('destroyed', 3, 4, 14)):
        label = f'stage={stage} cycle={cycle}'
        lines.append(images(label, batches * 48, batches * (64 if metal else 48), stage == 'live'))
        metrics = (f'macos resident_bytes={rss} physical_footprint_bytes=42' if metal else
                   f'linux rss_bytes={rss} rss_anon_bytes=1 fds=4')
        lines.append(f'scene3d.process {label} platform={metrics}')
    backend = 'metal' if metal else 'vulkan'
    lines.append(f'scene3d.pressure backend={backend} warmup_batches=1 batches=3 scene_frames=320 '
                 'empty_frames=13 elapsed_s=1.23 captured=0 retirement=ok')
    return '\n'.join(lines)


def cycles():
    lines = ['adapter=Test GPU software=0']
    for index in range(201):
        cycle = min(index // 2 + 1, 100)
        stage = 'idle' if index == 200 else ('closed' if index % 2 else 'open')
        label = f'stage={stage} cycle={cycle}'
        lines.append(images(label, cycle, cycle, stage == 'open'))
        lines.append(f'scene3d.process {label} platform=windows working_set_bytes={300 + index} '
                     'private_commit_bytes=123 handles=72')
        segments = 'local_usage_bytes=0 local_budget_bytes=55 non_local_usage_bytes=0 non_local_budget_bytes=0'
        if index == 1:
            segments = 'local=unavailable local_hresult=-1 non_local_usage_bytes=7 non_local_budget_bytes=14'
        if index == 199:
            segments = 'sample=unavailable reason=adapter_lookup hresult=-2'
        lines.append(f'scene3d.dxgi {label} node=0 luid=4 {segments}')
    lines.append('scene3d.cycles backend=dx12 cycles=100 frames=200 captured=0 idle_ms=3000 retirement=ok')
    return '\n'.join(lines)


class WatermarksTest(unittest.TestCase):
    def test_separate_warmup_and_destruction(self):
        report = summarize(pressure())
        self.assertTrue(report['software'])
        stages = report['stages']
        self.assertEqual(stages['warmup_live']['rss_bytes']['last'], 1000)
        self.assertEqual(stages['live']['rss_bytes'], dict(available=3, min=60, max=80, first=70, last=80))
        self.assertEqual(stages['empty']['samples'], 2)
        self.assertEqual(stages['destroyed']['rss_bytes']['last'], 14)
        metal = summarize(pressure(metal=True))
        self.assertEqual(metal['retired'], dict(color=192, depth=192, atlas=256))
        self.assertEqual(metal['stages']['destroyed']['physical_footprint_bytes']['last'], 42)

    def test_dxgi_missing_is_not_zero(self):
        report = summarize(cycles())
        closed = report['stages']['closed']
        self.assertEqual(closed['local_usage_bytes'], dict(available=98, min=0, max=0, first=None, last=None))
        self.assertEqual(closed['non_local_usage_bytes']['first'], 7)
        self.assertEqual(report['stages']['idle']['working_set_bytes']['last'], 500)
        missing = '\n'.join(line.partition(' luid=')[0] + ' sample=unavailable reason=missing_luid'
                            if line.startswith('scene3d.dxgi') else line for line in cycles().splitlines())
        result = summarize(missing)['stages']['open']['local_budget_bytes']
        self.assertEqual(result, dict(available=0, min=None, max=None, first=None, last=None))

    def test_dx12_single_batch(self):
        lines = ['adapter=GPU software=0 generation=1 backend=3']
        for stage, cycle, n in (('initial', 0, 0), ('live', 0, 1), ('warm', 0, 1),
                                ('live', 1, 2), ('destroyed', 1, 2)):
            label = f'stage={stage} cycle={cycle}'
            lines.append(images(label, 48 * n, 17 * n, stage == 'live'))
            lines.append(f'scene3d.process {label} platform=windows working_set_bytes=9 private_commit_bytes=8 handles=3')
            lines.append(f'scene3d.dxgi {label} node=0 sample=unavailable reason=missing_luid')
        lines.append('scene3d.pressure backend=dx12 warmup_batches=1 batches=1 scene_frames=160 '
                     'empty_frames=5 elapsed_s=9 captured=0 retirement=ok')
        report = summarize('\n'.join(lines))
        self.assertNotIn('empty', report['stages'])
        self.assertEqual(report['retired']['atlas'], 34)
        self.reject('\n'.join(lines), [('atlas_created=17', 'atlas_created=64')])

    def reject(self, text, changes):
        for old, new in changes:
            with self.subTest(old=old, new=new):
                self.assertIn(old, text)
                with self.assertRaises(ValueError):
                    summarize(text.replace(old, new, 1))

    def test_missing_duplicate_or_out_of_order(self):
        lines = pressure().splitlines()
        for bad in ([], lines[1:], lines[:-1], lines[:7] + lines[9:], lines[:8] + lines[7:],
                    lines[:7] + lines[9:11] + lines[7:9] + lines[11:], lines + lines):
            with self.assertRaises(ValueError):
                summarize('\n'.join(bad))

    def test_corrupt_counters_or_workload(self):
        self.reject(pressure(), [
            ('cycle=2', 'cycle=1'), ('color_created=48', 'color_created=50'),
            ('depth_retired=47', 'depth_retired=48'), ('color_retired=95', 'color_retired=1'),
            ('atlas_retired=192', 'atlas_retired=191'), ('ok=1', 'ok=0'),
            ('fds=4', 'fds=-2'), ('fds=4', 'fds=4 fds=5'), ('backend=1', 'backend=2'),
            ('empty_frames=13', 'empty_frames=12'), ('elapsed_s=1.23', 'elapsed_s=1e999'),
            ('captured=0', 'captured=1'), ('retirement=ok', 'retirement=failed')])
        self.reject(cycles(), [
            ('stage=idle', 'stage=closed'), ('luid=4', 'luid=9'), ('node=0', 'node=1'),
            ('non_local_usage_bytes=0', ''), ('local_hresult=-1', ''), ('idle_ms=3000', 'idle_ms=1'),
            ('stage=open cycle=1 node=0', 'stage=open cycle=2 node=0')])

    def test_cli_does_not_publish_partial_reports(self):
        with TemporaryDirectory() as tmp:
            a, b = Path(tmp) / 'a.log', Path(tmp) / 'b.log'
            a.write_text(pressure(), encoding='utf-8-sig')
            cmd = [sys.executable, '-B', str(ROOT / 'scripts/dev/scene_watermarks.py'), str(a), str(b)]
            b.write_text(cycles(), encoding='utf-8')
            reports = json.loads(subprocess.check_output(cmd, timeout=10))
            self.assertEqual([log['scenario'] for log in reports], ['pressure', 'cycles'])
            b.write_text('truncated', encoding='utf-8')
            result = subprocess.run(cmd, capture_output=True, timeout=10)
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(result.stdout)
            self.assertIn(b'b.log', result.stderr)


if __name__ == '__main__':
    unittest.main()
