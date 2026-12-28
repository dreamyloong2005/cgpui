"""Supervision, grant and image format checks. No GPU or mcpp process required."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import preview_session as preview
from preview_client_fixture_test import IMAGE, PIXELS, WINDOWS, read, windows
from preview_image import export


class SessionTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.enterContext(patch.object(preview, 'ROOT', self.root))
        self.enterContext(patch.object(sys, 'platform', 'linux'))
        self.enterContext(patch.dict(os.environ, CGPUI_RENDERER='dx12', CGPUI_EXIT_AFTER_FIRST_FRAME='1'))
        self.stream = self.enterContext(redirect_stdout(StringIO()))
        self.enterContext(redirect_stderr(StringIO()))
        self.build = self.enterContext(patch.object(subprocess, 'run'))
        self.transport = self.enterContext(patch.object(preview, 'Child'))
        self.child = self.transport.return_value.__enter__.return_value
        self.args = ['--system', 'x11', '--backend', 'vulkan']
        self.directory = self.root / 'target/x86_64-linux-gnu/0123456789abcdef'
        self.exe = self.directory / 'bin/inspector/lab_preview'
        self.exe.parent.mkdir(parents=True)
        self.exe.write_bytes(b'test')
        self.exe.chmod(0o755)
        self.config = dict(outputDir=str(self.directory), triple='x86_64-pc-linux-gnu', profile='release')
        self.artifact = dict(name='lab_preview', kind='bin', path=str(self.exe), launch='private')

    def event(self):
        data = dict(status='ok', configuration=self.config, artifacts=[self.artifact])
        event = dict(kind='mcpp.build', mcpp=dict(version='1'), data=data)
        self.build.return_value = subprocess.CompletedProcess([], 0, json.dumps(event).encode(), b'private')

    def test_default_no_grant_stops_on_denied_without_running_later_commands(self):
        self.event()
        self.child.exchange.side_effect = [windows(), ('CG1 2 12 3 denied 0', b'')]
        self.assertEqual(preview.main(self.args + ['--command', 'capture a', '--command', 'act a demo/slider right']), 1)
        self.assertEqual(self.child.exchange.call_count, 2)
        self.child.finish.assert_called_once()
        self.assertFalse(self.transport.call_args.kwargs['capture'])
        env = self.transport.call_args.kwargs['env']
        self.assertEqual((env['CGPUI_RENDERER'], env['CGPUI_LINUX_BACKEND']), ('vulkan', 'x11'))
        self.assertNotIn('CGPUI_EXIT_AFTER_FIRST_FRAME', env)
        self.assertFalse(list(self.root.rglob('*.png')))
        report, = self.root.rglob('report.json')
        self.assertNotIn('private', report.read_text() + self.stream.getvalue())
        self.assertEqual(json.loads(report.read_text())['receipts'][-1]['status'], 'denied')

    def test_granted_export_writes_unchanged_rgba_bytes_only_for_the_named_child(self):
        self.event()
        self.child.exchange.side_effect = [windows(WINDOWS.replace('capture=0', 'capture=1')),
                                           ('CG1 2 15 7 ' + IMAGE + ' 8', PIXELS)]
        self.assertEqual(preview.main(self.args + ['--allow-capture', '--command', 'capture b']), 0)
        self.assertTrue(self.transport.call_args.kwargs['capture'])
        png, = self.root.rglob('*.png')
        self.assertEqual(png.name, '2-b.png')
        data = png.read_bytes()
        self.assertIn(b'sRGB', data)
        self.assertEqual(zlib.decompress(data.split(b'IDAT')[1]), b'\0' + PIXELS)
        self.assertFalse(self.transport.call_args.args[0][0].exists())

    def test_linear_export_preserves_transfer_function_and_refuses_overwrite(self):
        path = self.root / 'linear.png'
        reply = read('capture', IMAGE.replace('srgb', 'linear'), PIXELS, True)
        export(path, reply)
        self.assertIn(b'gAMA' + (100000).to_bytes(4, 'big'), path.read_bytes())
        with self.assertRaises(FileExistsError):
            export(path, reply)

    def test_no_launch_on_unverified_output(self):
        for key, value in [('profile', 'dev'), ('triple', 'x86_64-pc-windows-msvc')]:
            with patch.dict(self.config, {key: value}), self.assertRaises(SystemExit):
                self.event()
                preview.main(self.args + ['--probe'])
        self.artifact['kind'] = 'lib'
        self.event()
        with self.assertRaises(SystemExit):
            preview.main(self.args + ['--probe'])
        self.transport.assert_not_called()
        self.assertNotIn('private', self.stream.getvalue())

    def test_invalid_platform_mode_and_limits(self):
        for args in [self.args, self.args + ['--command', 'windows', '--probe'],
                     self.args + ['--probe-disconnect', '--allow-capture'],
                     self.args + ['--probe-disconnect', '--probe'],
                     self.args + ['--probe', '--timeout-ms', '0'], self.args + ['--probe', '--jobs', '17'],
                     ['--system', 'x11', '--backend', 'dx12', '--probe']]:
            with self.assertRaises(SystemExit):
                preview.main(args)
        self.build.assert_not_called()


if __name__ == '__main__':
    unittest.main()
