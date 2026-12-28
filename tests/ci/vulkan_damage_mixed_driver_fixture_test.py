"""End-to-end recorder and offline replay with synthetic child processes only."""
from contextlib import redirect_stdout
from io import StringIO
import json
import unittest

from vulkan_damage_driver_fixture_test import DamageCampaign, driver
from vulkan_damage_mixed_fixture_test import fixture
from scripts.dev.compare_vulkan_damage import compare


class MixedCampaign(DamageCampaign):
    def setUp(self):
        super().setUp()
        self.include_plain()
        self.control = self.output.with_name('control')
        self.mixed = {mode: fixture(mode) for mode in self.logs}
        self.rows.extend(dict(file='vulkan_damage_' + name + '_test_support.cpp') for name in
                         ('overlay', 'sequence', 'changes', 'measure', 'profile_commands', 'output'))
        for row in self.rows:
            name = row['file'].split('/')[-1]
            source = name in ('vulkan_damage_history.cpp', 'vulkan_presentation.cpp',
                              'vulkan_frame_diagnostic_resources.cpp')
            row.update(file=('src/renderer/vulkan/' if source else 'tests/renderer/') + name,
                       arguments=['cl', '/O2', '/MT', '/DNDEBUG'])
        self.db.write_text(json.dumps(self.rows))

    def emit(self, args, **kwargs):
        if len(args) == 2:
            return super().emit(args, **kwargs)
        self.assertEqual(args[2:], ['mixed'])
        kwargs['stdout'].write(self.mixed[args[1]].encode())
        return driver.subprocess.CompletedProcess(args, 0)

    def run_group(self, plain=False, mixed=True):
        with redirect_stdout(StringIO()):
            return driver.record(self.exe, self.db, self.control if plain else self.output,
                                 6, untraced=plain, mixed=mixed)

    def replay(self):
        self.child.reset_mock()
        try:
            return compare(self.exe, self.db, self.output, self.control)
        finally:
            self.child.assert_not_called()

    def test_all_launches_and_offline_phase_pairs(self):
        self.run_group()
        self.run_group(plain=True)
        self.assertEqual(self.child.call_count, 26)
        self.assertTrue(all(c.args[0][2:] == ['mixed'] for c in self.child.call_args_list))
        result = self.replay()
        for name in ('plain', 'profiled'):
            self.assertEqual(result[name + '_identity']['mixed'], 1)
            self.assertEqual(result[name]['full_frames'], [780] * 6)
            metrics = result[name]['return_deltas']
            for phase in ('geometry', 'text', 'image', 'both'):
                self.assertEqual(metrics[phase + '_wall_p99_ns']['equal'], 6)
                self.assertNotIn(phase + '_gpu_p99_ns', metrics)
        path = self.control / 'inputs.json'
        inputs = json.loads(path.read_bytes())
        path.write_text(json.dumps(dict(inputs, mixed=True)))
        with self.assertRaisesRegex(ValueError, 'mixed workload'):
            self.replay()

    def test_individually_valid_groups_with_different_workloads(self):
        self.run_group()
        self.run_group(plain=True, mixed=False)
        with self.assertRaisesRegex(ValueError, 'workload'):
            self.replay()

    def test_geometry_cannot_verify_or_time_mixed(self):
        for plain, mode in ((False, 'verify'), (True, 'plain-full')):
            self.mixed[mode] = self.logs[mode]
            with self.assertRaises(ValueError):
                self.run_group(plain=plain)
            self.assertEqual(self.child.call_args.args[0][1:], [mode, 'mixed'])
            self.mixed[mode] = fixture(mode)
        for root in (self.output, self.control):
            self.assertFalse((root / 'report.json').exists())

    def test_reject_incomplete_or_debug_build_before_launch(self):
        row = next(r for r in self.rows if 'overlay_test_support' in r['file'])
        others = [r for r in self.rows if r != row]
        for extra in ([], [row, row], [dict(row, arguments=[*row['arguments'], '/Od'])],
                      [dict(row, file='other/vulkan_damage_overlay_test_support.cpp')]):
            self.db.write_text(json.dumps(others + extra))
            with self.assertRaisesRegex(ValueError, 'overlay_test_support'):
                self.run_group()
        self.child.assert_not_called()


if __name__ == '__main__':
    unittest.main()
