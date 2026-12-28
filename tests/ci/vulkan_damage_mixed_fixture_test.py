"""Synthetic mixed P6 campaigns. No native process, GPU or pixel evidence."""
import sys
from pathlib import Path
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.dev import vulkan_damage_plain as plain, vulkan_damage_samples as sampled
from scripts.dev import vulkan_damage_summary as summary
from scripts.dev.vulkan_damage_workload import check_recovery
from vulkan_damage_samples_fixture_test import DEVICE, VERIFIED as GEOMETRY


VERIFIED = f'damage.verified {DEVICE} frames=1320 period=60 partial=420 mixed=1\n'


def fixture(mode, *, separate=False):
    """Default synthetic driver: three images, seven local passes per twenty frames."""
    if mode == 'verify':
        return VERIFIED
    control = mode.startswith('plain-')
    tag = 'plain' if control else 'begin'
    extra = '' if control else ' device=9 driver=48 bits=36 tick_ps=1000 present_mode=2'
    lines = [f'damage.{tag} mode={mode} {DEVICE} warmup=120 frames=1200 period=60{extra} mixed=1']
    previous = {}
    for i in range(1320):
        step = i % 60
        layer = (0, 1, 0, 2, 0, 3)[step // 10]
        image = layer if separate and i >= 120 else i % 3
        region, draws = 'x=0 y=0 w=960 h=540', 147 + layer.bit_count()
        before, old = previous.get(image, (None, None))
        if mode.endswith('partial') and layer == old == 0 and step != before:
            x = 300 + 4 * min(step, before)
            width = 139 + 4 * abs(step - before)
            columns = sum(x < end and end - 120 < x + width for end in range(120, 961, 120))
            region, draws = f'x={x} y=218 w={width} h=103', 6 * columns + 3
        previous[image] = step, layer
        tick = 9000 if i < 120 else layer * 10 + i % 10
        clock = f'wall_ns={100 + tick} interval_ns={1000 + tick if i else 0}'
        if control:
            lines.append(f'damage.return i={i} draws={draws} {clock}')
        else:
            copies = int(i == 10 or i == 30)
            lines.append(f'damage.frame i={i} image={image} {region} reused=0 copies={copies} map_bytes=64 '
                         f'draws={draws} gpu_ns={200 + tick} record_ns=4 prepare_ns=5 submit_ns=6 wait_ns=70 '
                         f'acquire_ns=1 present_ns=2 {clock} local_bytes=123 nonlocal_bytes=0 private_bytes=1234')
    return '\n'.join([*lines, 'damage.end frames=1320', ''])


class MixedDamage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.verify = sampled.parse(VERIFIED, 'verify', mixed=True)
        cls.traced = {m: sampled.parse(fixture(m), m, mixed=True) for m in set(summary.ABBA)}
        cls.control = {m: plain.parse(fixture(m), m, mixed=True) for m in set(plain.ORDER)}

    def test_explicit_header_and_verification(self):
        for mode in ('verify', 'full', 'plain-full'):
            parser = plain.parse if mode.startswith('plain-') else sampled.parse
            text = fixture(mode)
            with self.assertRaises(ValueError):
                parser(text, mode)
            for replacement in ('', ' mixed=0', ' mixed=2', ' mixed=1 mixed=1'):
                with self.subTest(mode=mode, tag=replacement), self.assertRaises(ValueError):
                    parser(text.replace(' mixed=1', replacement), mode, mixed=True)
        for n in (0, 3, 598, 600, 1200):
            with self.assertRaises(ValueError):
                sampled.parse(VERIFIED.replace('420', str(n)), 'verify', mixed=True)

    def test_region_upload_and_reuse(self):
        samples = self.traced['partial']['samples']
        for i, change in ((10, dict(copies=0)), (30, dict(copies=0)), (70, dict(copies=1)),
                          (10, dict(reused=1)), (13, dict(reused=1)), (20, dict(reused=1)),
                          (20, dict(draws=15)), (23, dict(draws=147)), (50, dict(draws=148)),
                          (23, dict(image=1)), (19, dict(w=151))):
            rows = samples.copy()
            rows[i] = dict(samples[i], **change)
            with self.subTest(i=i, change=change), self.assertRaises(ValueError):
                sampled.validate(dict(self.traced['partial'], samples=rows), 'partial', mixed=True)
        rows = samples.copy()
        rows[14] = dict(rows[14], reused=1)
        sampled.validate(dict(self.traced['partial'], samples=rows), 'partial', mixed=True)

    def test_recovery_must_use_same_image_after_warmup(self):
        with self.assertRaisesRegex(ValueError, 'recovery'):
            sampled.parse(fixture('partial', separate=True), 'partial', mixed=True)

    def test_repeated_badge_step_is_not_an_overlay(self):
        # Supply one image's validated pass history. Returning to the
        # same geometry step forces a full pass, not another overlay.
        def history(*steps):
            return [dict(image=2, i=i, w=960 if full else 151) for i, full in steps]
        extra = history((121, False), (124, False), (184, True), (187, False))
        normal = self.traced['partial']['samples'][120:]
        check_recovery(extra + normal)
        # Two geometry frames at the same step after the overlay do
        # not form seed -> local, even if the next pass is regional.
        text = history((127, False), (130, True), (140, True))
        other = [row for row in normal if not 10 <= row['i'] % 60 < 20]
        with self.assertRaisesRegex(ValueError, 'recovery'):
            check_recovery(text + history((200, True), (203, False)) + other)

    def test_plain_draws_without_assuming_rotation(self):
        text = fixture('plain-partial')
        for i, draws in ((10, 147), (20, 15), (30, 149), (50, 148)):
            before = f'i={i} draws={self.control["plain-partial"]["samples"][i]["draws"]}'
            with self.subTest(i=i), self.assertRaises(ValueError):
                plain.parse(text.replace(before, f'i={i} draws={draws}'), 'plain-partial', mixed=True)
        plain.parse(text.replace('i=20 draws=147', 'i=20 draws=21'), 'plain-partial', mixed=True)

    def test_paired_metrics_and_workload_identity(self):
        for module, modes, logs in ((summary, summary.ABBA, self.traced), (plain, plain.ORDER, self.control)):
            runs = [logs[m] for m in modes] * 3
            for bad in (sampled.parse(GEOMETRY, 'verify'), dict(self.verify, mixed=True)):
                with self.assertRaises(ValueError):
                    module.summarize(bad, runs)
            mismatch = runs[0].copy()
            del mismatch['mixed']
            with self.assertRaises(ValueError):
                module.summarize(self.verify, [mismatch, *runs[1:]])
            report = module.summarize(self.verify, runs)
            self.assertEqual(report['identity']['mixed'], 1)
            metrics = report['processes'][1]['metrics']
            for i, name in enumerate(('geometry', 'text', 'image', 'both')):
                self.assertEqual(metrics[name + '_frames'], 200 if i else 600)
                self.assertEqual(metrics[name + '_wall_p50_ns'], 104 + i * 10)
                self.assertEqual(metrics[name + '_interval_p95_ns'], 1009 + i * 10)
                self.assertEqual(report['paired']['metrics'][name + '_wall_p99_ns']['equal'], 6)
            if module is summary:
                self.assertEqual(metrics['partial_frames'], 420)
                self.assertEqual(metrics['text_gpu_p99_ns'], 219)
                self.assertEqual(metrics['both_record_p95_ns'], 4)
            else:
                self.assertEqual(metrics['reduced_frames'], 420)
                self.assertNotIn('text_gpu_p99_ns', metrics)


if __name__ == '__main__':
    unittest.main()
