"""Simulate only the driver contract; no build, socket or device is involved."""
import json
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from media_range_smoke_fixture_test import artifact, build_row, report, smoke


class DriverTests(unittest.TestCase):
    def exercise(self, platform, enabled, profile, mjpeg=False, images=False):
        windows = platform == 'win32'
        suites, loops, databases = [], [], set()
        root = Path(self.enterContext(TemporaryDirectory())).resolve() / 'workspace'

        def run(args, env):
            self.assertNotIn('CGPUI_TEST_AUDIO', env)
            if args[-1] == 'tests/media_range_mjpeg':
                self.assertTrue((Path(env['CGPUI_MJPEG_FIXTURE']) / 'sync-mjpeg.avi').is_file())
            else:
                self.assertNotIn('CGPUI_MJPEG_FIXTURE', env)
            self.assertNotIn('DISPLAY', env)
            if 'scripts/dev/media_fixture.py' in args:
                self.assertFalse(suites or loops)
                if '--mjpeg' in args:
                    self.assertTrue(mjpeg)
                    artifact(args[-1] / 'sync-mjpeg.avi')
                else:
                    artifact(args[-1] / 'sync.avi')
            elif '-p' in args:
                self.assertEqual(args[0], 'pwsh' if windows else 'bash')
                self.assertEqual(args[-4:-1], ['--profile', profile, '-p'])
                if args[-1] == 'tests/media_images':
                    self.assertNotIn('CGPUI_MEDIA_FIXTURE', env)
                else:
                    self.assertTrue((Path(env['CGPUI_MEDIA_FIXTURE']) / 'sync.avi').is_file())
                db = Path(env['MCPP_COMPILE_COMMANDS'])
                self.assertFalse(db.exists())
                databases.add(db)
                suite = args[-1].removeprefix('tests/')
                suites.append(suite)
                if enabled and suite in smoke.LOOPBACK:
                    row, _ = build_row(root, suite, windows)
                    db.write_text(json.dumps([row]), encoding='utf8')
                return report(suite)
            else:
                self.assertTrue(enabled)
                kind = smoke.LOOPBACK[suites[-1]]
                self.assertEqual(args[-2], 'scripts/ci/media_' + kind + '_loopback.py')
                self.assertEqual(args[-1].stem, 'http_' + kind + '_loopback_test')
                self.assertTrue(args[-1].is_absolute() and args[-1].is_file())
                loops.append(kind)
            return ''

        inherited = {'CGPUI_TEST_AUDIO': '1', 'CGPUI_MJPEG_FIXTURE': 'ignored', 'DISPLAY': ':5'}
        with patch.object(smoke, 'ROOT', root), patch.object(sys, 'platform', platform), \
                patch.dict(os.environ, inherited), patch.object(smoke, 'run', side_effect=run):
            argv = ['--profile', profile] + (['--loopback'] if enabled else [])
            if mjpeg:
                argv.append('--mjpeg')
            if images:
                argv.append('--images')
            self.assertEqual(smoke.main(argv), 0)
        expected = ['media_range', 'media_range_avi', 'media_http', 'media_http_avi']
        if mjpeg:
            expected.extend(['media_range_mjpeg', 'media_http_mjpeg'])
        if images:
            expected.append('media_images')
        self.assertEqual(suites, expected)
        self.assertEqual(loops, (['wave', 'avi', 'mjpeg'] if mjpeg else ['wave', 'avi']) if enabled else [])
        self.assertEqual(len(databases), len(expected))
        self.assertFalse(any(path.exists() for path in databases))

    def test_no_server_without_opt_in(self):
        self.exercise('win32', False, 'release')
        self.exercise('linux', False, 'dev-lines')

    def test_same_build_binary_for_each_probe(self):
        self.exercise('win32', True, 'dev')
        self.exercise('linux', True, 'dev-lines')
        self.exercise('darwin', True, 'dev')

    def test_mjpeg_is_independent_of_network_permission(self):
        self.exercise('win32', False, 'release', True)
        self.exercise('linux', True, 'dev-lines', True)
        self.exercise('darwin', True, 'dev', True)

    def test_loopback_workflows_require_dispatch(self):
        for workflow, expected in [('phase-g-windows-linux', 2), ('phase-h-macos', 1)]:
            path = smoke.ROOT / '.github/workflows' / (workflow + '.yml')
            steps = path.read_text(encoding='utf8').split('\n      - ')
            selected = [step for step in steps if 'scripts/ci/media_range_smoke.py' in step]
            self.assertEqual(len(selected), expected)
            for step in selected:
                self.assertIn("if: github.event_name == 'workflow_dispatch'", step)
                self.assertIn('--loopback', step)
                self.assertIn('--mjpeg', step)
                if workflow == 'phase-g-windows-linux':
                    self.assertIn('--images', step)

    def test_mixed_consumer_is_separate_from_range_audit(self):
        self.exercise('win32', False, 'release', images=True)
        self.exercise('linux', True, 'dev-lines', mjpeg=True, images=True)
        self.assertNotIn('media_images', smoke.CASES)
        self.assertNotIn('media_images', smoke.LOOPBACK)
        log = report('media_images')
        marker = smoke.CHECKS['media_images']['mixed_decode_test']
        for invalid in (log.replace(marker, ''), log + marker + '\n', log.replace(marker, 'SKIP:')):
            with self.assertRaises(ValueError):
                smoke.verify_suite('media_images', invalid)


if __name__ == '__main__':
    unittest.main()
