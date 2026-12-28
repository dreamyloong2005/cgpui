"""Check the UIA/CG1 boundary with fixed receipts, not a simulated T3 result."""
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import preview_uia_probe as probe


class CG1:
    def __init__(self):
        self.values = dict(a=25, b=75)
        self.frames = dict(a=4, b=7)
        self.waits = []
        self.steps = []

    def call(self, verb, alias, argument):
        if verb == 'wait':
            self.waits.append((alias, argument))
        elif verb != 'tree' or argument:
            raise AssertionError('Only CG1 observation is permitted')
        return SimpleNamespace(status='ok', fields=dict(percent=str(self.values[alias]), revision='0',
                                                       frame=str(self.frames[alias])))

    def drive(self, step):
        self.steps.append(step)
        if step == 'child':
            self.values['b'] = 61
            self.frames['b'] += 1
        elif step == 'root':
            self.values['a'] = 38
            self.frames['a'] += 1


class UiaProbeTests(unittest.TestCase):
    def test_each_target_advances_independently(self):
        cg = CG1()
        frames = probe.exercise(cg, cg.drive)
        self.assertEqual(cg.steps, ['child', 'root', 'verify'])
        self.assertEqual(cg.waits, [('b', '8 61'), ('a', '5 38')])
        self.assertEqual(frames, [dict(a=4, b=7), dict(a=4, b=8), dict(a=5, b=8)])

    def test_stale_frame_or_cross_window_write_stops_before_second_action(self):
        for other in (False, True):
            cg = CG1()

            def broken(step):
                cg.drive(step)
                if other:
                    cg.values['a'] = 61
                else:
                    cg.frames['b'] = 7

            with self.subTest(other=other), self.assertRaises(ValueError):
                probe.exercise(cg, broken)
            self.assertEqual(cg.steps, ['child'])

    def test_closed_session_or_unknown_step_never_launches_client(self):
        with patch.object(probe.subprocess, 'run') as run:
            for pid, step in [(None, 'child'), (123, 'request')]:
                with self.assertRaises(RuntimeError):
                    probe.uia(SimpleNamespace(pid=pid), step)
            run.assert_not_called()


if __name__ == '__main__':
    unittest.main()
