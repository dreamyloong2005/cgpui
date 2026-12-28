"""CPU-only checks for the independent Wayland clock and the S6 validation verdict."""
from contextlib import ExitStack, redirect_stderr, redirect_stdout
from io import StringIO
import os
from pathlib import Path
import sys
import unittest
from unittest.mock import MagicMock, Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import measure_wayland_admission as admission
import wayland_roundtrip as clock


class WaylandRoundtrip(unittest.TestCase):
    def test_intersection_is_per_sample_and_preserves_full_rtt(self):
        # The longest full round trip is not the longest overlap. Touching
        # either endpoint must not count, even for very slow replies.
        base = 1 << 55
        samples = [(0, 100), (100, 120), (121, 128), (130, 131), (135, 250)]
        shifted = ((base + a, base + b) for a, b in samples)
        self.assertEqual(clock.summarize(shifted, base + 118, base + 135),
                         dict(samples=3, peak_ns=20, overlap_ns=7, duration_ns=17))
        self.assertEqual(clock.summarize([(1, 25)], 5, 15),
                         dict(samples=1, peak_ns=24, overlap_ns=10, duration_ns=10))

    def test_missing_or_unordered_samples_are_not_latency_evidence(self):
        for samples in ([], [(0, 5), (10, 15)], [(8, 6)], [(7, 9), (6, 7)], [(4, 7), (6, 9)]):
            with self.subTest(samples=samples), self.assertRaises(ValueError):
                clock.summarize(samples, 5, 10)
        for end in (4, 5):
            with self.assertRaises(ValueError):
                clock.summarize([(3, 10)], 5, end)

    def test_never_consume_the_application_connection(self):
        run = Mock()
        with patch.dict(os.environ, WAYLAND_SOCKET='42'), self.assertRaises(ValueError):
            clock.observe(run)
        run.assert_not_called()

    def test_hung_monitor_is_reaped_without_retrying_the_probe(self):
        for ready in (False, True):
            with (self.subTest(ready=ready), patch.dict(os.environ),
                  patch.object(clock.multiprocessing, 'get_context') as context):
                os.environ.pop('WAYLAND_SOCKET', None)
                pipe, run = MagicMock(), Mock(return_value=1)
                context.return_value.Pipe.return_value = (pipe, MagicMock())
                worker = context.return_value.Process.return_value
                worker.is_alive.return_value = True
                pipe.poll.side_effect = [ready, False]
                pipe.recv.return_value = None
                with self.assertRaises(TimeoutError):
                    clock.observe(run)
                self.assertEqual(run.call_count, int(ready))
                worker.kill.assert_called_once()
                worker.join.assert_called_once()
                worker.close.assert_called_once()


class WaylandAdmission(unittest.TestCase):
    def setUp(self):
        stack = ExitStack()
        self.addCleanup(stack.close)
        stack.enter_context(redirect_stdout(StringIO()))
        stack.enter_context(redirect_stderr(StringIO()))
        stack.enter_context(patch.object(sys, 'platform', 'linux'))
        stack.enter_context(patch.dict(os.environ, CGPUI_LINUX_BACKEND='wayland', WAYLAND_DISPLAY='fixture'))
        os.environ.pop('WAYLAND_SOCKET', None)
        self.validate = stack.enter_context(patch.object(admission.probe, 'main'))
        self.observe = stack.enter_context(patch.object(admission, 'observe'))

    def test_keep_each_failure_even_if_the_compositor_stalled(self):
        summary = clock.summarize([(0, 4_000_000_000)], 0, 3_900_000_000)
        self.observe.side_effect = lambda run: (run(), summary)
        for flags, results, expected in ((['--allow-software'], [1, 0], 1),
                                         (['--queue'], [0, 1], 1), ([], [0, 0], 0)):
            with self.subTest(flags=flags):
                self.observe.reset_mock()
                self.validate.reset_mock()
                self.validate.side_effect = results
                self.assertEqual(admission.main(['bin', '--runs', '2', *flags]), expected)
                self.assertEqual(self.observe.call_count, 2)
                self.assertEqual(self.validate.call_count, 2)
                for invocation in self.validate.call_args_list:
                    exe, *forwarded = invocation.args[0]
                    self.assertEqual(Path(exe).resolve(), Path('bin').resolve())
                    self.assertEqual(forwarded, flags)

    def test_observer_failure_is_not_a_probe_result(self):
        for error in (TimeoutError('no reply'), OSError('disconnected')):
            self.observe.side_effect = error
            self.assertEqual(admission.main(['bin', '--runs', '1']), 2)
        self.validate.assert_not_called()

    def test_refuse_wrong_backend_unbounded_runs_or_software_queue(self):
        for platform, backend, args in (
                ('win32', 'wayland', []), ('linux', 'x11', []), ('linux', 'auto', []),
                ('linux', 'wayland', ['--runs', '0']), ('linux', 'wayland', ['--runs', '101']),
                ('linux', 'wayland', ['--queue', '--allow-software'])):
            with (self.subTest(args=args, platform=platform, backend=backend),
                  patch.object(sys, 'platform', platform), patch.dict(os.environ, CGPUI_LINUX_BACKEND=backend)):
                try:
                    status = admission.main(['bin', *args])
                except SystemExit as error:
                    status = error.code
                self.assertEqual(status, 2)
        self.observe.assert_not_called()
        self.validate.assert_not_called()


if __name__ == '__main__':
    unittest.main()
