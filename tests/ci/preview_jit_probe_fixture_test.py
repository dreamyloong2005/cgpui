"""H7 workload and timing with scripted clocks. No compiler, renderer or application."""
from contextlib import nullcontext
from itertools import count
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace as Row
import unittest
from unittest.mock import MagicMock, Mock, call, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import preview_jit_probe as probe
import preview_jit_steps as steps


class ProgressWorkload(unittest.TestCase):
    def test_timing_and_sample_boundaries(self):
        samples = list(range(20, 0, -1))
        self.assertEqual(steps.timing(samples), dict(samples_ns=list(range(20, 0, -1)), p50_ns=10, p95_ns=19))
        self.assertEqual(steps.timing([2, 1, 3])['p95_ns'], 3)
        for bad in ([], [0], [-1, 1], [True], [1.0]):
            self.assertRaises(ValueError, steps.timing, bad)
        with patch.object(probe, 'Supervisor') as start:
            for bad in (True, 2.0, -2, 0, 1, 3, 101, 102):
                with self.assertRaises(ValueError):
                    probe.probe(Path('clang-repl.exe'), 'dx12', 1, bad)
            self.assertRaises(ValueError, probe.probe, None, 'dx12', 1, 2)
            start.assert_not_called()

    def test_only_fixed_policies_for_both_windows(self):
        app = Path(self.enterContext(TemporaryDirectory()))
        main = app / 'preview.cpp'
        main.write_text('lab::Progress scene;\nauto child = std::make_unique<lab::Progress>();', 'utf-8')
        policy = steps.configure(app)
        self.assertEqual(main.read_text('utf-8').count('set_layout({.fine_adjust = fine});'), 2)
        self.assertEqual(steps.read_step(policy), 50)
        policy.write_bytes(b'constexpr bool policy = true;\n')
        self.assertEqual(steps.read_step(policy), 5)
        for bad in (b'', b'constexpr bool policy = true;\n%quit\n', b'#include "test.hpp"', b'\xff'):
            policy.write_bytes(bad)
            with self.assertRaises(ValueError):
                steps.read_step(policy)
        client = Mock()
        for bad in (None, True, 5.0, 25, '50'):
            with self.assertRaises(ValueError):
                steps.apply(client, bad, (1, 1))
        client.call.assert_not_called()

    def test_two_window_checks(self):
        def frame(percent, number):
            fields = dict(percent=percent, revision='4', focused='1', frame=number)
            fields['demo/slider'] = '0,0,200,10'
            return Row(status='ok', fields=fields)

        for fault in ('none', 'revision', 'percent', 'focused', 'demo/slider', 'stale'):
            a, b = frame('75', '6'), frame('25', '9')
            client = Mock()
            client.call.side_effect = [a, b]
            if fault == 'none':
                self.assertEqual(steps.frames(client), ((6, 9), 4))
                self.assertEqual(client.call.call_args_list, [call('tree', 'a'), call('tree', 'b')])
                continue
            if fault == 'stale':
                b.status = 'stale'
            elif fault == 'demo/slider':
                del b.fields[fault]
            else:
                b.fields[fault] = '0'
            with self.subTest(fault=fault), self.assertRaises(RuntimeError):
                steps.frames(client)

    def test_reload_must_advance_both_frames_and_match_request(self):
        client = Mock()
        reply = Row(status='ok', number=8, fields=dict(revision='8', frame='7', other='10'))
        client.call.return_value = reply
        for step, action in ((5, 'fine-adjust'), (50, 'adjust')):
            self.assertEqual(steps.apply(client, step, (6, 9)), 8)
            verb, alias, payload = client.call.call_args.args
            self.assertEqual((verb, alias), ('reload', 'a'))
            self.assertEqual(json.loads(payload), dict(schema=1, scene='progress',
                                                       layout={'demo/slider': {'action': action}}))
        for field, stale in [('revision', '7'), ('frame', '6'), ('other', '9')]:
            with patch.dict(reply.fields, {field: stale}), self.assertRaises(RuntimeError):
                steps.apply(client, 5, (6, 9))


class ProbeTests(unittest.TestCase):
    def install(self, name, **kw):
        return self.enterContext(patch.object(probe, name, **kw))

    def setUp(self):
        self.policy = Path(self.enterContext(TemporaryDirectory())) / 'policy.hpp'
        self.run = Row(pid=7, client=Mock(), build=dict(sha256='old', timing_ns=dict(total=400, launch_to_ready=70)))
        self.run.client.child.pid = 7
        self.clock = self.install('clock', side_effect=count())
        self.install('_peak', return_value=89)
        for name in ('_act', '_broken_header', 'verify_step'):
            self.install(name)
        self.install('frames', return_value=((6, 9), 8))
        self.apply = self.install('apply', return_value=8)
        self.tool = MagicMock(pid=9, tool_bytes=345, peak_bytes=125)
        self.tool.__enter__.return_value = self.tool
        self.tool.__exit__.side_effect = lambda *_: setattr(self.tool, 'pid', None)
        self.tool.update.side_effect = lambda step: step
        self.tool.diagnostic.return_value = probe.FAILURE
        self.start = self.install('JitTool', return_value=self.tool)

    def test_h4_ready_excludes_retirement(self):
        def rebuild(version):
            self.assertEqual(version, 1)
            self.run.client.child.pid = None
            self.run.pid += 1
            self.run.client.child = Mock(pid=self.run.pid)
            phases = dict(build_stage=1, export=2, migration=4, checkpoint=8, launch_to_ready=16,
                          verify=5, handoff=10, retire=40, total=86)
            self.run.build = dict(sha256=steps.read_step(self.policy), timing_ns=phases)

        self.run.rebuild = rebuild
        self.clock.side_effect = [10, 12, 110, 120, 124, 230]
        result = probe._rebuild(self.run, self.policy, 2)
        self.assertEqual(result['save_to_ready']['samples_ns'], [33, 35])
        self.assertEqual(result['save_to_retirement']['samples_ns'], [100, 110])
        self.assertEqual((result['cold_build_and_launch_ns'], result['cold_launch_ns']), (400, 70))
        self.run.rebuild = Mock()
        self.clock.side_effect = count()
        with self.assertRaisesRegex(RuntimeError, 'retired predecessor'):
            probe._rebuild(self.run, self.policy, 2)

    def test_separate_cold_warm_compiler_and_no_jit_baseline(self):
        self.assertNotIn('evaluation', probe._reload(self.run, self.policy, 2))
        self.start.assert_not_called()
        self.clock.side_effect = [0, 5, 12, 30, 50, 52, 56, 62, 70, 74, 85, 88]
        report = probe._reload(self.run, self.policy, 2, Path('clang-repl.exe'))
        self.assertEqual((report['cold_update_ns'], report['first_evaluation_ns']), (30, 7))
        self.assertEqual(report['dispatch_to_ready']['samples_ns'], [6, 3])
        self.assertEqual(report['save_to_ready']['samples_ns'], [12, 18])
        self.assertEqual(report['evaluation']['samples_ns'], [4, 11])
        self.assertEqual(self.tool.update.call_args_list, [call(5), call(50), call(5)])
        self.assertEqual(steps.read_step(self.policy), 50)
        self.tool.diagnostic.assert_called_once()
        self.assertIsNone(self.tool.pid)

    def test_reject_wrong_tool_or_preview(self):
        def restart():
            self.tool.pid = 10
            return probe.FAILURE

        close = self.tool.__exit__.side_effect
        for fault, message in [('shared', 'separate tool'), ('step', 'Wrong Progress'),
                               ('revision', 'preview process'), ('diagnostic', 'diagnostic'),
                               ('restart', 'restarted'), ('exit', 'not retired')]:
            self.tool.pid = 7 if fault == 'shared' else 9
            self.tool.update.side_effect = (lambda step: 50) if fault == 'step' else (lambda step: step)
            self.apply.return_value = 7 if fault == 'revision' else 8
            self.tool.diagnostic.return_value = 'unknown' if fault == 'diagnostic' else probe.FAILURE
            self.tool.diagnostic.side_effect = restart if fault == 'restart' else None
            self.tool.__exit__.side_effect = None if fault == 'exit' else close
            with self.subTest(fault=fault), self.assertRaisesRegex(RuntimeError, message):
                probe._reload(self.run, self.policy, 2, Path('clang-repl.exe'))

    def host(self, software):
        self.install('Supervisor').return_value.__enter__.return_value = self.run
        self.install('build_preview', return_value=(self.policy.parent, None, {}))
        self.install('source_workspace', return_value=nullcontext((self.policy.parent, 3)))
        self.install('configure', return_value=self.policy)
        self.run.client.device = ('41', software)

    def test_software_preview_is_not_hardware(self):
        self.host('1')
        with self.assertRaisesRegex(RuntimeError, 'hardware'):
            probe.probe(Path('clang-repl.exe'), 'vulkan', 2, 2)
        self.start.assert_not_called()

    def test_reversed_order_has_no_h4_results(self):
        self.host('0')
        self.run.client.child.pid, self.run.build['image_bytes'] = None, 99
        calls = self.install('_reload', side_effect=['jit', 'direct'])
        result = probe.probe(Path('clang-repl.exe'), 'dx12', 2, 2, reload_control=True)
        self.assertEqual((result['h7'], result['h3'], result['h4']), ('jit', 'direct', None))
        self.assertEqual([len(c.args) for c in calls.call_args_list], [4, 3])


if __name__ == '__main__':
    unittest.main()
