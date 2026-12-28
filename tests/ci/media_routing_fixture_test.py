"""Check evidence and environment isolation without opening an audio connection."""
from contextlib import nullcontext, redirect_stdout
from io import BytesIO, StringIO
import os
from pathlib import Path
import sys
import unittest
from unittest.mock import Mock, call, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from media_private_pulse import isolated_env
import media_routing as route
from media_routing import check_route

A = '4\tcgpui_a\tmodule-null-sink.c'
B = '17\tcgpui_b\tmodule-null-sink.c'
PAIR = A + '\n' + B


class VirtualOutputs(unittest.TestCase):
    def test_no_host_audio_or_display_context(self):
        inherited = dict(PULSE_COOKIE='old', PULSE_SERVER='old', PULSE_CLIENTCONFIG='old',
                         DISPLAY=':2', WAYLAND_DISPLAY='wayland', XDG_RUNTIME_DIR='old',
                         DBUS_SESSION_BUS_ADDRESS='old', CGPUI_TEST_AUDIO='1', HOME='old')
        with patch.dict(os.environ, inherited):
            env = isolated_env(Path('private'))
            self.assertEqual(env['HOME'], 'private')
            for name in ('XDG_RUNTIME_DIR', 'PULSE_STATE_PATH', 'PULSE_RUNTIME_PATH'):
                self.assertEqual(env[name], 'private')
            self.assertFalse((inherited.keys() - {'HOME', 'XDG_RUNTIME_DIR'}) & env.keys())
            self.assertEqual(os.environ['PULSE_SERVER'], 'old')

    def check(self, sinks, streams, expected='cgpui_a', removed=False):
        replies = {'sinks': sinks, 'sink-inputs': streams}

        def control(*command):
            self.assertEqual(command[:2], ('list', 'short'))
            return replies[command[2]]

        with redirect_stdout(StringIO()):
            check_route(control, expected, removed)

    def test_verify_sink_by_id_not_list_order(self):
        self.check(B + '\n' + A, '17\t4')
        self.check(PAIR, '4\t17', expected='cgpui_b')
        self.check(A, '6\t4', removed=True)

    def test_no_credit_for_wrong_missing_or_ambiguous_route(self):
        for sinks, streams, removed in (
                ('4', '1\t4', False), (PAIR, '0', False), (PAIR, 'bad\t4', False),
                (PAIR, '0\t17', False), (PAIR, '0\t0', False), (PAIR, '', False),
                (PAIR, '1\t4\n2\t4', False), (A, '1\t4', False), (PAIR, '0\t4', True),
                (PAIR.replace('17', '4'), '0\t4', False), (PAIR + '\n' + B, '0\t4', False)):
            with self.subTest(sinks=sinks, streams=streams), self.assertRaises(ValueError):
                self.check(sinks, streams, removed=removed)

    def test_driver_uses_current_build_for_all_probes(self):
        outputs = {'lab_media_route': 'route-exe', 'lab_media_watch': 'watch-exe', 'lab_media_picker': 'picker-exe'}
        argv = ['media_routing.py', '--profile', 'release', '--module-dir', 'modules']
        with (patch.object(sys, 'platform', 'linux'), patch.object(sys, 'argv', argv),
              patch.object(route, 'TemporaryDirectory', return_value=nullcontext('private')),
              patch.object(route.subprocess, 'run') as run,
              patch.object(route, 'parse_build', return_value=(None, 'build')),
              patch.object(route, 'select_artifacts', return_value=outputs) as select,
              patch.object(route, 'exercise') as play, patch.object(route.media_watch, 'exercise') as watch,
              patch.object(route.media_watch, 'exercise_picker') as picker):
            route.main()
        self.assertEqual(run.call_count, 2)  # One build, one fixture generation.
        select.assert_called_once_with('build', route.ROOT / 'target', tuple(outputs), profile='release')
        args = ('route-exe', Path('private').resolve() / 'sync', Path('modules'))
        self.assertEqual(play.call_args_list, [call(*args), call(*args, paused=True)])
        picker.assert_called_once_with('picker-exe', args[1], Path('modules'), check_route)
        watch.assert_called_once_with('watch-exe', Path('modules'))

    def test_playback_and_pause_handshakes(self):
        for paused in (False, True):
            control = Mock(side_effect=[PAIR, '0\t4', PAIR, '1\t17', '', A, '2\t4', ''])
            server = nullcontext(({}, control, '22', Mock()))
            player = Mock(stdin=BytesIO())
            player.wait.return_value = 0
            with (self.subTest(paused=paused), patch.object(route, 'server', return_value=server),
                  patch.object(route, 'child', return_value=nullcontext(player)) as child,
                  patch.object(route, 'expect') as expect, redirect_stdout(StringIO())):
                route.exercise('route', 'fixture', None, paused=paused)
                self.assertEqual(child.call_args.args[0], ['route', '--paused'] if paused else ['route'])
                self.assertEqual(player.stdin.getvalue(), b'next\n' * (3 if paused else 2))
                control.assert_any_call('unload-module', '22')
                expect.assert_any_call(player, 'route.paused b' if paused else 'route.ready b')
                player.wait.assert_called_once_with(timeout=5)


if __name__ == '__main__':
    unittest.main()
