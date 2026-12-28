"""Rebuild instrumentation must not include the previous preview's idle time."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import preview_rebuild
from preview_transition import Transition


class TransitionTests(unittest.TestCase):
    def test_disjoint_intervals_and_immutable_previous_reports(self):
        with patch('preview_transition.perf_counter_ns', side_effect=[1, 3, 3, 10, 21]) as clock:
            timing = Transition()
            timing.mark('build_stage')
            timing.mark('migration')
            initial = timing.report_ns()
            timing.mark('launch_to_ready')
            timing.mark('handoff')
            self.assertEqual(initial, dict(build_stage=2, migration=0, total=2))
            final = timing.report_ns()
            self.assertEqual(final, dict(build_stage=2, migration=0, launch_to_ready=7, handoff=11, total=20))
            self.assertEqual(clock.call_count, 5)

    def test_never_overwrite_or_double_count_a_stage(self):
        with patch('preview_transition.perf_counter_ns', side_effect=[10, 12, 13, 14, 8]):
            timing = Transition()
            timing.mark('export')
            for bad in ('export', 'total', 'verify'):
                with self.assertRaises(ValueError):
                    timing.mark(bad)
            self.assertEqual(timing.report_ns(), dict(export=2, total=2))

    def test_reentrant_lifecycle_is_denied_even_if_compilation_fails(self):
        with patch.object(sys, 'platform', 'linux'):
            run = preview_rebuild.Supervisor('x11', 'vulkan')

        def overlap(*args):
            for action in (run.__enter__, lambda: run.rebuild(2), lambda: run.__exit__(None, None, None)):
                with self.assertRaisesRegex(RuntimeError, 'already in progress'):
                    action()
            raise SystemExit('failed')

        with patch.object(preview_rebuild, 'stage', overlap):
            for _ in range(2):
                with self.assertRaisesRegex(RuntimeError, 'build failed'):
                    run.__enter__()
                self.assertIsNone(run.pid)


if __name__ == '__main__':
    unittest.main()
