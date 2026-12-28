"""H2 compiler deadlines and native child cleanup. No compiler or probe is launched."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import time
import unittest
from unittest.mock import Mock, patch

import live_effect_probe as probe
import compile_shaders as tools
from live_effect_process import compilation, stop_child


class LiveDeadlines(unittest.TestCase):
    def test_slang_version_requires_success_and_nonempty_output(self):
        with patch.object(tools.subprocess, 'run') as run:
            for rc, out, err in ((19, '2026.1', ''), (19, '', 'Slang 2026.1 failed'), (0, '', ' \n')):
                with self.subTest(rc=rc, out=out, err=err), self.assertRaises(SystemExit):
                    run.return_value = subprocess.CompletedProcess([], rc, out, err)
                    tools.slangc_version('slangc')
            for out, err in (('2026.1\n', ''), ('', '2026.1\n')):
                run.return_value = subprocess.CompletedProcess([], 0, out, err)
                self.assertEqual(tools.slangc_version('slangc'), '2026.1')

    def test_native_exit_and_report_share_the_original_deadline(self):
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.enterContext(patch.object(probe, 'print', create=True))
        child = self.enterContext(patch.object(probe.subprocess, 'Popen')).return_value
        self.enterContext(patch.object(probe.threading, 'Thread'))
        get = self.enterContext(patch.object(probe.queue, 'Queue')).return_value.get
        self.enterContext(patch.object(probe, 'EffectWatch'))
        syntax = self.enterContext(patch.object(probe, 'SyntaxRejection')).return_value
        syntax.advance.side_effect = lambda watch, *_: watch
        report = self.enterContext(patch.object(probe, 'diff_report'))
        clock = self.enterContext(patch.object(probe.time, 'monotonic'))
        child.poll.return_value = 0

        def advance(at, value):
            if at == late:
                clock.return_value = 180.
            return value

        def receive(timeout):
            line = next(lines)
            if line is None:
                return advance('queue', None)
            clock.return_value = 179.99
            return line

        get.side_effect = receive
        child.wait.side_effect = lambda timeout: advance('wait', 0)
        report.side_effect = lambda *a, **kw: advance('report', None)
        syntax.finish.side_effect = lambda _: advance('finish', None)
        for late in ('queue', 'wait', 'report', 'finish'):
            with self.subTest(late=late):
                clock.return_value = 0.
                lines = iter([*(f'step {i}' for i in range(6)), 'diff fixture', None])
                child.wait.reset_mock()
                report.reset_mock()
                syntax.finish.reset_mock()
                with self.assertRaises(TimeoutError):
                    probe.run(root / 'probe', 'dx12', root, root, target='dx12')
                self.assertAlmostEqual(get.call_args.kwargs['timeout'], .01)
                if late == 'queue':
                    child.wait.assert_not_called()
                else:
                    self.assertAlmostEqual(child.wait.call_args.kwargs['timeout'], .01)
                self.assertEqual(report.called, late in ('report', 'finish'))
                self.assertEqual(syntax.finish.called, late == 'finish')

    def test_slow_poll_cannot_return_success_after_budget(self):
        with patch.object(tools.time, 'monotonic', return_value=101.):
            with self.assertRaises(TimeoutError), compilation(100.):
                pass  # A synchronous tool returned late without raising.
            with self.assertRaises(TimeoutError), compilation(100.), compilation(110.):
                self.assertEqual(tools.tool_deadline.get(), 100.)
        self.assertIsNone(tools.tool_deadline.get())

    def test_one_shared_deadline_for_version_compile_and_validation(self):
        with patch.object(tools.subprocess, 'run', return_value=subprocess.CompletedProcess([], 0, '2026.1', '')) as run:
            with patch.object(tools.time, 'monotonic', side_effect=[91., 94., 99., 101.]):
                with self.assertRaises(subprocess.TimeoutExpired), compilation(100.):
                    tools.slangc_version('slangc')
                    tools.run(['slangc', '-target', 'spirv'])
                    tools.run(['spirv-val', 'stage.spv'])
                    tools.run(['dxc', '-dumpbin', 'stage.dxil'])
            self.assertEqual([call.kwargs['timeout'] for call in run.call_args_list], [9., 6., 1.])
            tools.run(['offline'])
            self.assertIsNone(run.call_args.kwargs.get('timeout'))

    def test_compile_timeout_cannot_become_expected_rejection(self):
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        report = root / 'report'
        report.mkdir()
        with patch.object(probe.subprocess, 'Popen') as launch, patch.object(probe, 'EffectWatch') as watcher:
            child = launch.return_value
            child.stdout = []
            child.poll.return_value = None
            watcher.return_value.poll.side_effect = subprocess.TimeoutExpired('slangc', 1)
            with self.assertRaises(subprocess.TimeoutExpired):
                probe.run(root / 'probe', 'dx12', root, report, target='dx12')
            child.terminate.assert_called_once()
            child.wait.assert_called_once_with(timeout=5)
            self.assertFalse(list(report.iterdir()))
            self.assertIsNone(tools.tool_deadline.get())

    def test_expired_before_launch_and_stubborn_child(self):
        with self.assertRaises(subprocess.TimeoutExpired), compilation(time.monotonic() - 1):
            tools.slangc_version('never-start')
        self.assertIsNone(tools.tool_deadline.get())
        child = Mock()
        child.poll.return_value = None
        child.wait.side_effect = [subprocess.TimeoutExpired('probe', 5), -1]
        stop_child(child)
        child.terminate.assert_called_once()
        child.kill.assert_called_once()
        self.assertEqual([c.kwargs['timeout'] for c in child.wait.call_args_list], [5, 5])
        done = Mock()
        done.poll.return_value = 0
        stop_child(done)
        done.terminate.assert_not_called()
        done.kill.assert_not_called()


if __name__ == '__main__':
    unittest.main()
