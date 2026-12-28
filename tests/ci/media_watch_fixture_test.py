"""Protocol, private ownership and notification checks without a live audio service."""
from contextlib import nullcontext, redirect_stdout
from io import BytesIO, StringIO
from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import Mock, call, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import media_private_pulse as pulse
import media_watch as watch


class WatchProtocol(unittest.TestCase):
    def receive(self, chunks, times):
        probe = Mock()
        with (patch.object(pulse, 'os') as io, patch.object(pulse, 'select') as select,
              patch.object(pulse, 'time') as clock, redirect_stdout(StringIO()) as output):
            clock.monotonic.side_effect = times
            select.select.return_value = ([probe.stdout], [], [])
            io.read.side_effect = chunks
            pulse.expect(probe, 'ready')
        self.assertEqual(output.getvalue(), 'ready\n')
        return [entry.args[-1] for entry in select.select.call_args_list]

    def test_fragments_share_one_deadline(self):
        self.assertEqual(self.receive([b're', b'ady', b'\n'], [0, 1, 5, 12]), [14, 10, 3])
        with self.assertRaisesRegex(RuntimeError, 'Timeout'):
            self.receive([b'r', b'e'], [0, 0, 14, 15])

    def test_eof_partial_line_or_wrong_reply(self):
        for chunks in ([b''], [b'ready', b''], [b're', b'no'], [b'ready!']):
            with self.subTest(chunks=chunks), self.assertRaisesRegex(RuntimeError, 'Expected'):
                self.receive(chunks, [0, 0, 1])

    def test_only_owned_process_is_stopped(self):
        daemon = Mock()
        daemon.poll.return_value = None
        daemon.wait.side_effect = [subprocess.TimeoutExpired('private', 3), 0]
        with (patch.object(pulse, 'TemporaryDirectory', return_value=nullcontext('private')),
              patch.object(Path, 'is_socket', return_value=True),
              patch.object(pulse, 'child', return_value=nullcontext(daemon)),
              patch.object(subprocess, 'check_output', side_effect=['1', '2']) as ctl,
              pulse.server() as (env, _, module, stop)):
            self.assertEqual(module, '2')
            stop()
            self.assertEqual(ctl.call_count, 2)
            for entry in ctl.call_args_list:
                self.assertEqual(entry.args[0][:4], ['pactl', '--server', env['PULSE_SERVER'], 'load-module'])
            self.assertIn('sink_name=cgpui_b', ctl.call_args.args[0])
            self.assertIn('sink_properties=device.description=CGPUI_Initial_B', ctl.call_args.args[0])
            daemon.terminate.assert_called_once_with()
            daemon.kill.assert_called_once_with()
            self.assertEqual(daemon.wait.call_args_list, [call(timeout=3), call(timeout=3)])
            daemon.poll.return_value = 0
            with self.assertRaisesRegex(RuntimeError, 'before requested stop'):
                stop()

    def run_watch(self, stream='', index='3', code=0):
        env, events = {}, Mock()
        events.control.side_effect = [stream, '', '', index, '']
        server = nullcontext((env, events.control, '2', events.stop))
        probe = Mock(stdin=BytesIO())
        probe.wait.return_value = code
        with (patch.object(watch, 'server', return_value=server),
              patch.object(watch, 'child', return_value=nullcontext(probe)),
              patch.object(watch, 'expect', events.expect)):
            watch.exercise('watch', None)
        self.assertEqual(env, {'CGPUI_TEST_PRIVATE_PULSE': '1'})
        self.assertEqual(probe.stdin.getvalue(), b'U')
        probe.wait.assert_called_once_with(timeout=5)
        idle = call.control('list', 'short', 'sink-inputs')
        self.assertEqual(events.mock_calls, [
            call.expect(probe, 'watch.ready'), idle, call.control('unload-module', '2'),
            call.expect(probe, 'watch.removed'), idle,
            call.control('load-module', 'module-null-sink', 'sink_name=cgpui_b', 'rate=48000', 'channels=2',
                         'sink_properties=device.description=CGPUI_Restored_B'),
            call.expect(probe, 'watch.restored'), idle, call.stop(),
            call.expect(probe, 'watch.ok virtual=1 service=unavailable hotplug=untested')])

    def test_observe_remove_restore_and_service_loss(self):
        self.run_watch()

    def test_no_credit_for_stream_bad_reload_or_failed_probe(self):
        with self.assertRaisesRegex(RuntimeError, 'playback'):
            self.run_watch(stream='0\t4')
        with self.assertRaisesRegex(ValueError, 'restore'):
            self.run_watch(index='bad')
        with self.assertRaisesRegex(RuntimeError, 'failed'):
            self.run_watch(code=1)


if __name__ == '__main__':
    unittest.main()
