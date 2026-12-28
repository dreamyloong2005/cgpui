"""The Linux decoder gate must not count skipped samples or inherit audio consent."""
import os
from io import StringIO
from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/ci'))
import media_offline
from media_mjpeg_offline_test import MJPEG, PROBE

DECODE = """SKIP: Media Foundation decode requires Windows
AVI 320x180 duration_us=6000000 DIB/PCM, seek, cancellation and EOS OK
sndfile: "sync.wav"
sndfile: "sync.flac"
sndfile: PCM, seek, EOS and cancellation OK; no audio device tested
"""
OFFLINE = """media.offline unavailable=2 source_retained=1 autoplay_cancelled=1
SKIP: set CGPUI_TEST_AUDIO=1 to reconnect to the real server
"""


class OfflineTests(unittest.TestCase):
    def setUp(self):
        self.enterContext(patch.object(sys, 'platform', 'linux'))

    def test_missing_samples_or_live_reconnect_do_not_pass(self):
        media_offline.verify(DECODE, OFFLINE)
        for marker in ('AVI ', 'sync.wav', 'sync.flac', 'PCM, seek'):
            with self.subTest(marker=marker), self.assertRaises(ValueError):
                media_offline.verify(DECODE.replace(marker, 'SKIP'), OFFLINE)
        live = 'media.suspend muted=1\n'
        for logs in ((DECODE, 'SKIP: missing fixture'), (DECODE, OFFLINE * 2), (DECODE + live, OFFLINE),
                     (DECODE, OFFLINE + 'media.offline default_reopened=1'), (DECODE, OFFLINE + live)):
            with self.subTest(logs=logs), self.assertRaises(ValueError):
                media_offline.verify(*logs)

    def test_invalid_cli_never_runs_external_commands(self):
        with patch.object(subprocess, 'run') as run, patch.object(sys, 'stderr', StringIO()):
            for argv in (['--profile'], ['--profile', 'asan'], ['--profile', 'dev'], ['--audio']):
                with self.subTest(argv=argv), self.assertRaises(SystemExit) as error:
                    media_offline.main(argv)
                self.assertEqual(error.exception.code, 2)
            run.assert_not_called()

    def test_external_failure_keeps_diagnostics_and_skips_later_steps(self):
        failure = subprocess.CalledProcessError(1, ['pkg-config'], output='missing dependency')
        with (patch.object(subprocess, 'run', side_effect=failure) as run,
              patch.object(sys, 'stdout', StringIO()) as log, self.assertRaises(subprocess.CalledProcessError)):
            media_offline.main([])
        self.assertIn('missing dependency', log.getvalue())
        self.assertEqual(run.call_count, 1)

    def test_default_and_explicit_profiles_are_forwarded_to_all_suites(self):
        with patch.object(sys, 'argv', ['media_offline.py']):
            self.exercise(None, 'dev-lines')
        for profile in ('dev-lines', 'release'):
            self.exercise(['--profile', profile], profile)

    def exercise(self, argv, profile):
        calls = []

        def run(args, *, env, check, **kwargs):
            self.assertTrue(check)
            self.assertEqual(kwargs['cwd'], media_offline.ROOT)
            self.assertEqual(env['CGPUI_TEST_DISPLAY'], 'session')
            self.assertFalse({'CGPUI_TEST_AUDIO', 'CGPUI_MEDIA_FILE', 'DISPLAY', 'WAYLAND_DISPLAY'} & env.keys())
            self.assertTrue(env['PULSE_SERVER'].startswith('unix:/dev/null/'))
            folder = Path(env['CGPUI_MEDIA_FIXTURE'])
            self.assertTrue(folder.is_absolute() and folder.parent.is_dir())
            self.assertNotEqual(folder, Path('inherited'))
            calls.append(args)
            compressed = 'tests/media_mjpeg' in args
            self.assertEqual(env.get('CGPUI_MJPEG_FIXTURE'), str(folder.with_name('mjpeg')) if compressed else None)
            report = {'tests/media_mjpeg': MJPEG, 'mjpeg_probe': PROBE, 'pulse_offline': OFFLINE}.get(args[-1], DECODE)
            return subprocess.CompletedProcess(args, 0, report)

        inherited = dict(CGPUI_TEST_AUDIO='1', CGPUI_MEDIA_FILE='/file', CGPUI_MEDIA_FIXTURE='inherited',
                         CGPUI_MJPEG_FIXTURE='old', PULSE_SERVER='inherited', DISPLAY=':2', WAYLAND_DISPLAY='wl')
        with (patch.dict(os.environ, inherited), patch.object(media_offline.subprocess, 'run', side_effect=run),
              patch('builtins.print')):
            media_offline.main(argv)
            self.assertEqual({key: os.environ[key] for key in inherited}, inherited)
        folder = calls[1][-1]
        self.assertFalse(folder.parent.exists())
        test = ['bash', 'scripts/dev/test.sh', '--profile', profile, '-p']
        self.assertEqual(calls, [
            ['pkg-config', '--exists', 'sndfile', 'libpulse'],
            [sys.executable, '-B', 'scripts/dev/media_fixture.py', '--output', folder],
            ['flac', '--silent', '-o', folder / 'sync.flac', folder / 'sync.wav'],
            [*test, 'tests/media'],
            [sys.executable, '-B', 'scripts/dev/media_fixture.py', '--mjpeg', '--output', folder.with_name('mjpeg')],
            [*test, 'tests/media_mjpeg'], [*test, 'tests/media_player', 'mjpeg_probe'], [*test, 'tests/media_player', 'pulse_offline'],
        ])


if __name__ == '__main__':
    unittest.main()
