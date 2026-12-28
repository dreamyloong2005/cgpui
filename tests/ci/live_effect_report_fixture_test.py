"""T2 Slang probe: both windows, one adapter, actual display protocol and exact recovery."""
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from live_effect_report import audit, diff_report, save_sample


class ShaderReportTests(unittest.TestCase):
    def setUp(self):
        self.steps = [f'step {n} revision={revision} frame={n+3} other_frame={n+1} '
                      'system=wayland pixels=ok attribution=ok trace=ok software=1 llvmpipe (LLVM 22.1.8)'
                      for n, revision in enumerate([1, 1, 2, 3, 3, 5])]
        self.diff = 'diff 7 1 5 1 400 240 1 ' + '0000ffff' * 64

    def test_complete_blue_probe_is_an_intentional_failure_not_a_golden(self):
        with TemporaryDirectory() as tmp, patch('builtins.print'):
            folder = Path(tmp)
            diff_report(folder, 'vulkan', 'wayland', self.steps, self.diff, 5)
            result = json.loads((folder / 'report.json').read_bytes())
            self.assertEqual(result['status'], 'intentional-mismatch')
            self.assertEqual(result['mismatches'], 64)
            self.assertEqual(result['level'], 'T2')
            self.assertEqual(result['physical'], 'unverified')
            self.assertTrue(result['software'])
            self.assertEqual(result['system'], 'wayland')
            self.assertEqual(result['requested_target'], 'dual')
            self.assertEqual(len(list(folder.glob('*.png'))), 3)

    def test_measured_and_traced_observations_are_separate(self):
        off = [s.replace('trace=ok', 'trace=off') for s in self.steps]
        self.assertEqual(audit(off, 'wayland', True)['timeline'], 'off')
        with self.assertRaises(ValueError):
            audit(off, 'wayland')
        with self.assertRaises(ValueError):
            audit(self.steps, 'wayland', True)

    def test_backend_and_frame_checks(self):
        for pair in [('other_frame=5', 'other_frame=4'), ('revision=3', 'revision=4'),
                     ('software=1', 'software=0'), ('llvmpipe', 'gpu'), ('wayland', 'x11'),
                     ('frame=7', 'frame=5'), ('pixels=ok', 'pixels=bad'), ('attribution=ok', '')]:
            steps = self.steps.copy()
            steps[4] = steps[4].replace(*pair)
            with self.subTest(pair=pair), self.assertRaises(ValueError):
                audit(steps, 'wayland')
        with self.assertRaises(ValueError):
            audit(self.steps[:-1], 'wayland')
        with self.assertRaises(ValueError):
            audit(self.steps, 'x11')

    def test_not_just_any_mismatch(self):
        for a, b in [(' 5 ', ' 3 '), (' 400 ', ' 0 '), (' 1 400', ' nan 400'),
                     ('0000ffff', '00ff00ff'), ('0000ffff', 'ff0000ff'), ('0000ffff', '0000ff00')]:
            with TemporaryDirectory() as tmp, self.subTest(a=a, b=b):
                with self.assertRaises(ValueError):
                    diff_report(Path(tmp), 'vulkan', 'wayland', self.steps, self.diff.replace(a, b), 5)
                self.assertFalse(list(Path(tmp).iterdir()))

    def test_hardware_adapter_from_win32_steps(self):
        steps = [s.replace('wayland', 'win32').replace('software=1', 'software=0') for s in self.steps]
        self.assertFalse(audit(steps, 'win32')['software'])

    def test_metal_readback_is_not_a_physical_input_verdict(self):
        steps = [s.replace('wayland', 'cocoa').replace('software=1 llvmpipe (LLVM 22.1.8)', 'software=0 Apple GPU')
                 for s in self.steps]
        with TemporaryDirectory() as tmp, patch('builtins.print'):
            folder = Path(tmp)
            for backend, system, rows in [('vulkan', 'cocoa', steps), ('metal', 'wayland', self.steps),
                                          ('metal', 'cocoa', steps[:5] + self.steps[5:])]:
                with self.subTest(backend=backend, system=system), self.assertRaises(ValueError):
                    diff_report(folder, backend, system, rows, self.diff, 5, requested_target=backend)
            for target in ('dual', 'vulkan'):
                with self.subTest(target=target), self.assertRaises(ValueError):
                    diff_report(folder, 'metal', 'cocoa', steps, self.diff, 5, requested_target=target)
            self.assertFalse(list(folder.iterdir()))
            diff_report(folder, 'metal', 'cocoa', steps, self.diff, 5, requested_target='metal')
            report = json.loads((folder / 'report.json').read_bytes())
            self.assertEqual(report['requested_target'], 'metal')
            self.assertEqual((report['backend'], report['system'], report['adapter']), ('metal', 'cocoa', 'Apple GPU'))
            self.assertFalse(report['software'])
            self.assertEqual(report['physical'], 'unverified')
            self.assertEqual(report['input'], 'TestContext')
            self.assertEqual(report['mismatches'], 64)

    def test_saves_advance_both_recovery_frames_then_every_revision(self):
        first = save_sample(self.steps, [], [6, 9, 7], 6, 10)
        self.assertEqual(first, dict(revision=6, a=9, b=7, us=10))
        self.assertEqual(save_sample(self.steps, [first], [7, 11, 8], 7, 9)['revision'], 7)
        for rows, values in [([], [6, 8, 7]), ([], [6, 9, 6]), ([], [7, 9, 7]),
                             ([first], [7, 9, 8]), ([first], [7, 10, 7]), ([first], [8, 10, 8])]:
            with self.subTest(values=values), self.assertRaises(ValueError):
                save_sample(self.steps, rows, values, values[0], 50)
        with self.assertRaises(ValueError):
            save_sample(self.steps, [], [6, 9, 7], 7, 50)
