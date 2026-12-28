"""Check the Darwin media gate without opening a device or running the build."""
from io import StringIO
import os
from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
import media_macos
from media_mjpeg_offline_test import MJPEG, PROBE

AUDIO = 'audiofile: WAV frames=288000, AIFF/CAF, seek, EOS and cancellation OK; no device tested\n'
AVI = 'AVI 320x180 duration_us=6000000 DIB/PCM, seek, cancellation and EOS OK\n'
RENDER = ('PCM render: bounds, planes, gain, source clock, resampling and reset OK (no device)\n'
          'PCM timing: split packets, underrun, reset and queued timeout OK (no device)\n'
          'PCM transfer: packets=32768 frames=1015533 OK (no device)\n')
SNAPSHOT = 'coreaudio.devices count=0\n'
WATCH = 'coreaudio.watch cycles=4 interrupted=4 timeouts=4 notifications=0\n'
DEVICES = SNAPSHOT * 4 + WATCH
TRANSITIONS = 'Caption transitions: order, stale, duplicate and early events OK (no window)\n'


class MacMediaGate(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.object(sys, 'platform', 'darwin'))
        self.output = self.enterContext(patch.object(sys, 'stdout', StringIO()))

    def test_wrong_host_or_cli_never_launches_commands(self):
        with patch.object(subprocess, 'run') as call, patch.object(sys, 'stderr', StringIO()):
            for argv in (['--audio'], ['--profile', 'dev-lines'], ['--pro', 'release']):
                with self.assertRaises(SystemExit):
                    media_macos.main(argv)
            with patch.object(sys, 'platform', 'linux'), self.assertRaises(SystemExit):
                media_macos.main([])
            call.assert_not_called()

    def test_external_failure_keeps_diagnostics(self):
        error = subprocess.CalledProcessError(1, ['fixture'], output='cannot create fixture')
        with patch.object(subprocess, 'run', side_effect=error) as call, self.assertRaises(subprocess.CalledProcessError):
            media_macos.main([])
        self.assertIn(error.output, self.output.getvalue())
        self.assertEqual(call.call_count, 1)

    def exercise(self, profile=None, mutate=lambda logs: None):
        calls = []
        logs = []

        def run(command, *, env, **kwargs):
            if not calls:
                sync = command[-1]
                self.assertTrue(sync.is_absolute() and sync.parent.is_dir() and not sync.exists())
                jpeg = sync.with_name('mjpeg')
                logs.extend([f"media.sync: {sync / 'sync.wav'} and {sync / 'sync.avi'}\n",
                             f"media.sync: {jpeg / 'sync-mjpeg.avi'} (MJPG/PCM16, 150 frames)\n",
                             AUDIO, AVI, MJPEG, RENDER, DEVICES, PROBE, TRANSITIONS])
                mutate(logs)
            self.assertEqual(kwargs, dict(cwd=media_macos.ROOT, check=True, text=True,
                                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT))
            calls.append((command, {k: v for k, v in env.items() if k.startswith('CGPUI_')}))
            return subprocess.CompletedProcess(command, 0, logs[len(calls) - 1])

        inherited = dict(CGPUI_TEST_AUDIO='1', CGPUI_MEDIA_FIXTURE='old', CGPUI_MJPEG_FIXTURE='old',
                         CGPUI_MEDIA_FILE='other', CGPUI_UNKNOWN='not trusted')
        with patch.dict(os.environ, inherited), patch.object(subprocess, 'run', side_effect=run):
            media_macos.main([] if profile is None else ['--profile', profile])
            self.assertEqual({k: os.environ[k] for k in inherited}, inherited)
        sync = calls[0][0][-1]
        jpeg = sync.with_name('mjpeg')
        self.assertFalse(sync.parent.exists())
        make = [sys.executable, '-B', 'scripts/dev/media_fixture.py']
        test = ['bash', 'scripts/dev/test.sh', '--profile', profile or 'dev', '-p']
        regular = {'CGPUI_MEDIA_FIXTURE': str(sync)}
        self.assertEqual(calls, [
            ([*make, '--output', sync], {}), ([*make, '--mjpeg', '--output', jpeg], {}),
            ([*test, 'tests/media', 'audiofile'], regular), ([*test, 'tests/media', 'avi_test'], regular),
            ([*test, 'tests/media_mjpeg'], {'CGPUI_MJPEG_FIXTURE': str(jpeg)}),
            ([*test, 'tests/media_render'], {}), ([*test, 'tests/media_player', 'coreaudio_devices'], {}),
            ([*test, 'tests/media_player', 'mjpeg_probe'], {}),
            ([*test, 'tests/media_player', 'caption_transitions'], {})])
        self.assertIn(f"media.macos profile={profile or 'dev'} programs=12 playback=untested physical_sync=untested",
                      self.output.getvalue().splitlines())

    def test_profiles_and_isolated_fixtures(self):
        for profile in (None, 'dev', 'release'):
            self.exercise(profile)

    def test_every_stage_requires_its_own_unique_evidence(self):
        for index in range(9):
            for bad in ('', 'duplicate', 'SKIP: no fixture\n', 'media.coreaudio muted=1\n', 'media.suspend muted=1\n'):
                def alter(logs):
                    original = logs[index]
                    logs[index] = original * 2 if bad == 'duplicate' else (original + bad if bad else '')
                with self.subTest(index=index, bad=bad), self.assertRaises(ValueError):
                    self.exercise(mutate=alter)
        for log in (RENDER, MJPEG):
            for line in log.splitlines(keepends=True):
                with self.subTest(line=line), self.assertRaises(ValueError):
                    self.exercise(mutate=lambda logs: logs.__setitem__(logs.index(log), log.replace(line, '')))

    def test_real_notifications_change_snapshot_count(self):
        changed = SNAPSHOT * 4 + 'coreaudio.devices count=256\n' + WATCH.replace('4 notifications=0', '3 notifications=1')
        media_macos.verify_devices(changed)
        for bad in (changed.replace('=256', '=257'), changed.replace('notifications=1', 'notifications=0'),
                    DEVICES + WATCH, SNAPSHOT + DEVICES, DEVICES.replace('interrupted=4', 'interrupted=3')):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                media_macos.verify_devices(bad)


if __name__ == '__main__':
    unittest.main()
