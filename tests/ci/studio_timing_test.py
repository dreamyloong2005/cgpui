"""Shared Studio schedule and statistics; no native runtime or wall clock required."""
from hashlib import sha256
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import Mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import studio_elf_scenarios, studio_elf_timing, studio_timing as timing


class SharedTimingTests(unittest.TestCase):
    def setUp(self):
        self.folder = Path(self.enterContext(TemporaryDirectory())).resolve() / 'trial'
        self.programs = {}
        self.expected = 'lab_studio.exe'
        for name in ('release', 'ship-size', 'ship-gw', 'ship-lto'):
            exe = self.folder.parent / name / self.expected
            exe.parent.mkdir()
            exe.write_bytes(name.encode())
            self.programs[name] = (exe, sha256(name.encode()).hexdigest())

    def test_rotation_host_and_logs_for_four_profiles(self):
        launches, checks = [], []

        def run(exe, digest, path):
            timing._check(exe, digest, self.expected)
            self.assertEqual(path.parent, self.folder)
            index, slot = divmod(len(launches), 4)
            self.assertEqual(path.name, f'{index:04d}-{slot:02d}-{exe.parent.name}.txt')
            launches.append(exe.parent.name)
            return dict(log=path.name)

        runs = timing.interleave(self.programs, self.folder, 5, self.expected, run,
                                 check_host=lambda: checks.append(len(launches)))
        self.assertFalse((self.folder / 'home').exists())
        self.assertEqual(checks, [0, 4, 8, 12, 16, 20])
        names = list(self.programs)
        for index, offset in enumerate((0, 0, 1, 2, 3, 0)):
            group = [row['variant'] for row in runs if row['round'] == index]
            self.assertEqual(group, names[offset:] + names[:offset])
        self.assertEqual(launches, [row['variant'] for row in runs])
        self.assertEqual(len({row['log'] for row in runs}), 24)

    def test_linux_wrapper_preserves_home_and_monitoring_api(self):
        run = Mock(return_value={})
        studio_elf_timing.interleave(self.programs, self.folder, 1, self.expected, run)
        self.assertTrue((self.folder / 'home').is_dir())
        self.assertEqual(run.call_count, 8)
        self.assertIs(studio_elf_timing.summarize, timing.summarize)
        self.assertIs(studio_elf_scenarios.stages, timing.stages)
        self.assertEqual(studio_elf_scenarios.METRICS, timing.METRICS)

    def test_reject_wrong_binary_and_post_run_drift(self):
        run = Mock(return_value={})
        with self.assertRaisesRegex(ValueError, 'timing program'):
            timing.interleave(self.programs, self.folder, 1, 'lab_studio', run)
        run.assert_not_called()
        self.assertFalse(self.folder.exists())

        def change(exe, digest, log):
            if log.name.startswith('0001-03'):
                self.programs['release'][0].write_bytes(b'changed')
            return {}

        with self.assertRaisesRegex(ValueError, 'timing program'):
            timing.interleave(self.programs, self.folder, 1, self.expected, change)

    def test_stop_on_host_change_before_first_measured_round(self):
        run = Mock(return_value={})
        check = Mock(side_effect=(None, ValueError('adapter changed')))
        with self.assertRaisesRegex(ValueError, 'adapter changed'):
            timing.interleave(self.programs, self.folder, 4, self.expected, run, check_host=check)
        self.assertEqual(run.call_count, len(self.programs))
        self.assertEqual(check.call_count, 2)

    def test_exclude_warmup_and_keep_exact_five_percent_boundary(self):
        runs = []
        for name, ms in zip(self.programs, (0.1, 0.105, 0.106, 0.09), strict=True):
            for index, value in enumerate((99, ms)):
                text = (f'first_data_ms=1 first_pdf_ms={value}\r\nslow_frame=4 total_ms=8\r\n'
                        'field_ready_ms=2 marker_pixels=25 total_ms=500')
                runs.append(dict(variant=name, round=index, **timing.stages(text)))
        stats, review = timing.summarize(self.programs, runs, 'first_pdf_ms', 'ms')
        self.assertEqual(stats['ship-size']['p95_delta_pct'], 5)
        self.assertEqual(stats['ship-lto']['p95_delta_ms'], -0.01)
        self.assertEqual(review, ['ship-gw'])


if __name__ == '__main__':
    unittest.main()
