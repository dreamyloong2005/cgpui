"""Model picker acknowledgements and independent server evidence without any audio device."""
from contextlib import nullcontext, redirect_stdout
from io import StringIO
from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import Mock, call, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from media_routing import check_route
import media_watch as watch


class PickerProtocol(unittest.TestCase):
    def exercise(self, initial='5\t12', missing='', restored='', retry='6\t19', final='',
                 module='22', status=0, writes=(1, 1)):
        env, events = {'PULSE_SERVER': 'unix:/private/native'}, Mock()
        # Restoring the same name does not preserve either numerical index.
        events.control.side_effect = ['4\tcgpui_a\n12\tcgpui_b', initial, '', missing, module, restored,
                                      '19\tcgpui_b\n4\tcgpui_a', retry, final]
        session = nullcontext((env, events.control, '14', events.stop))
        probe = Mock()
        probe.stdin.write = events.send
        events.send.side_effect = writes
        probe.wait = events.wait
        events.wait.return_value = status
        with (patch.object(watch, 'server', return_value=session) as server,
              patch.object(watch, 'child', return_value=nullcontext(probe)) as child,
              patch.object(watch, 'expect', events.expect), redirect_stdout(StringIO())):
            watch.exercise_picker('picker', Path('fixture'), 'modules', check_route)
        server.assert_called_once_with('modules')
        self.assertEqual(env, {'PULSE_SERVER': 'unix:/private/native', 'CGPUI_TEST_PRIVATE_PULSE': '1',
                               'CGPUI_MEDIA_FIXTURE': 'fixture'})
        child.assert_called_once_with(['picker'], env, stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0)
        sinks = call.control('list', 'short', 'sinks')
        streams = call.control('list', 'short', 'sink-inputs')
        self.assertEqual(events.mock_calls, [
            call.expect(probe, 'picker.paused b'), sinks, streams,
            call.control('unload-module', '14'), call.expect(probe, 'picker.missing b'), streams,
            call.control('load-module', 'module-null-sink', 'sink_name=cgpui_b', 'rate=48000', 'channels=2',
                         'sink_properties=device.description=CGPUI_Restored_B'),
            call.expect(probe, 'picker.restored b'), streams, call.send(b'R'),
            call.expect(probe, 'picker.retry b'), sinks, streams, call.send(b'Q'),
            call.expect(probe, 'picker.ok virtual=1 hotplug=untested'), call.wait(timeout=5), streams])

    def test_explicit_retry_after_same_id_restore(self):
        self.exercise()

    def test_no_stream_before_retry_or_after_close(self):
        for stage in ('missing', 'restored', 'final'):
            with self.subTest(stage=stage), self.assertRaisesRegex(RuntimeError, 'playback'):
                self.exercise(**{stage: '5\t4'})

    def test_reject_wrong_missing_duplicate_or_stale_route(self):
        for kwargs in ({'initial': '5\t4'}, {'retry': ''}, {'retry': '6\t12'}, {'retry': '6\t19\n7\t19'}):
            with self.subTest(kwargs=kwargs), self.assertRaisesRegex(ValueError, 'one stream'):
                self.exercise(**kwargs)

    def test_reject_failed_restore_command_or_exit(self):
        with self.assertRaisesRegex(ValueError, 'restore'):
            self.exercise(module='bad')
        for writes in ((0,), (1, 0)):
            with self.subTest(writes=writes), self.assertRaisesRegex(RuntimeError, 'command'):
                self.exercise(writes=writes)
        with self.assertRaisesRegex(RuntimeError, 'probe failed'):
            self.exercise(status=1)


if __name__ == '__main__':
    unittest.main()
