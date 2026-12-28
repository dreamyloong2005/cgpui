"""Exercise the isolated Dock launcher without starting Xvfb, mcpp or the app."""
from contextlib import redirect_stderr, redirect_stdout
from hashlib import sha256
from io import StringIO
import json
import os
from pathlib import Path
import stat
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import call, patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import dock_xvfb_probe as dock

OK = ('dock.system ok system=x11 backend=vulkan input=xvfb-xtest '
      'cancel=escape,focus-loss restore=reused redock=ok undo=ok physical=unverified\n')


class DockLauncher(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.enterContext(patch.object(dock, 'ROOT', self.root))
        self.enterContext(patch.dict(os.environ, DISPLAY=':0', XAUTHORITY='session-auth',
                                    WAYLAND_DISPLAY='wayland-0', WAYLAND_SOCKET='4',
                                    CGPUI_RENDERER='dx12', CGPUI_DOCK_XVFB_PID='9999',
                                    CGPUI_EXIT_AFTER_FIRST_FRAME='1', VK_DRIVER_FILES='/test/icd.json'))
        self.stdout = self.enterContext(redirect_stdout(StringIO()))
        self.stderr = self.enterContext(redirect_stderr(StringIO()))
        self.run = self.enterContext(patch.object(subprocess, 'run'))
        self.start = self.enterContext(patch.object(subprocess, 'Popen'))
        self.server = self.start.return_value
        self.server.pid = 123
        self.server.poll.return_value = None
        self.enterContext(patch.object(dock.secrets, 'randbelow', return_value=17))
        self.display = self.enterContext(patch.object(dock, 'display_number', return_value=':30017'))
        directory = self.root / 'target/x86_64-linux-gnu/0123456789abcdef'
        self.exe = directory / 'bin/tests-dock/lab_dock_system'
        self.exe.parent.mkdir(parents=True)
        self.exe.write_bytes(b'fixture')
        self.exe.chmod(0o700)
        self.config = dict(profile='release', triple='x86_64-pc-linux-gnu', outputDir=str(directory))
        self.bin = dict(name=dock.TARGET, path=str(self.exe), kind='bin', launch='private')

    def result(self, code=0, stdout=OK):
        data = dict(configuration=self.config, artifacts=[self.bin], status='ok')
        event = dict(kind='mcpp.build', mcpp=dict(version='1'), data=data)
        self.run.side_effect = [subprocess.CompletedProcess([], 0, json.dumps(event).encode(), b'private'),
                                subprocess.CompletedProcess([], code, stdout)]

    def test_only_this_build_and_private_server_with_fresh_authority(self):
        self.result()
        dock.probe(self.root)
        build, app = self.run.call_args_list
        self.assertEqual(build.args[0], ['bash', 'scripts/dev/build.sh', '--profile', 'release',
                                        '-j', '1', '-p', 'tests/dock', '--message-format', 'json'])
        exe = self.root / dock.TARGET
        self.assertEqual(app.args[0], [exe, 'vulkan', 'x11'])
        self.assertEqual(exe.read_bytes(), b'fixture')
        self.assertIn(sha256(b'fixture').hexdigest(), self.stdout.getvalue())
        self.assertNotIn('private', self.stdout.getvalue() + self.stderr.getvalue())
        server = self.start.call_args
        auth = self.root / 'Xauthority'
        self.assertEqual(server.args[0], ['Xvfb', ':30017', '-displayfd', '1', '-screen', '0', '1920x1080x24',
                                          '-nolisten', 'tcp', '-nolisten', 'unix', '-noreset', '-auth', str(auth)])
        self.assertNotIn('DISPLAY', server.kwargs['env'])
        self.assertEqual(server.kwargs['env']['XAUTHORITY'], str(auth))
        record = auth.read_bytes()
        self.assertEqual(record[:-16], b'\xff\xff\0\0\0\0\0\x12MIT-MAGIC-COOKIE-1\0\x10')
        if os.name == 'posix':
            self.assertEqual(stat.S_IMODE(auth.stat().st_mode), 0o600)
        env = app.kwargs['env']
        self.assertEqual((env['DISPLAY'], env['XAUTHORITY'], env['CGPUI_DOCK_XVFB_PID']),
                         (':30017', str(auth), '123'))
        self.assertEqual((env['CGPUI_LINUX_BACKEND'], env['CGPUI_RENDERER'], env['VK_DRIVER_FILES']),
                         ('x11', 'vulkan', '/test/icd.json'))
        self.assertFalse({'WAYLAND_DISPLAY', 'WAYLAND_SOCKET', 'CGPUI_EXIT_AFTER_FIRST_FRAME'} & env.keys())
        self.assertEqual(os.environ['DISPLAY'], ':0')
        self.server.terminate.assert_called_once()
        self.server.wait.assert_called_once_with(timeout=3)

    def test_no_stale_output_or_wrong_package(self):
        misplaced = self.exe.parent.parent / 'another' / dock.TARGET
        misplaced.parent.mkdir()
        misplaced.write_bytes(b'other')
        misplaced.chmod(0o700)
        for key, value in [('profile', 'dev'), ('triple', 'wrong-os'), ('path', str(misplaced))]:
            with self.subTest(key=key), patch.dict(self.bin if key == 'path' else self.config, {key: value}):
                self.result()
                with self.assertRaises(SystemExit):
                    dock.probe(self.root)
        self.start.assert_not_called()
        self.assertNotIn('private', self.stdout.getvalue() + self.stderr.getvalue())

    def test_bad_startup_never_launches_on_session_display(self):
        self.result()
        self.display.side_effect = TimeoutError
        with self.assertRaises(TimeoutError):
            dock.probe(self.root)
        self.assertEqual(self.run.call_count, 1)
        self.server.terminate.assert_called_once()
        self.server.wait.assert_called_once_with(timeout=3)

    def test_reject_unexpected_server_display(self):
        self.result()
        self.display.return_value = ':0'
        with self.assertRaisesRegex(RuntimeError, 'Unexpected'):
            dock.probe(self.root)
        self.assertEqual(self.run.call_count, 1)
        self.server.terminate.assert_called_once()

    def test_dead_server_cannot_pass(self):
        self.result()
        self.server.poll.side_effect = [None, 1, 1]
        with self.assertRaisesRegex(RuntimeError, 'during'):
            dock.probe(self.root)
        self.server.terminate.assert_not_called()
        self.server.kill.assert_not_called()
        self.server.wait.assert_called_once_with(timeout=3)

    def test_failure_and_hung_server_are_reaped(self):
        self.run.side_effect = subprocess.TimeoutExpired('dock', 60)
        self.server.wait.side_effect = [subprocess.TimeoutExpired('Xvfb', 3), 0]
        with patch.object(dock, 'stage', return_value=(self.exe, 'digest')), self.assertRaises(subprocess.TimeoutExpired):
            dock.probe(self.root)
        self.server.terminate.assert_called_once()
        self.server.kill.assert_called_once()
        self.assertEqual(self.server.wait.call_args_list, [call(timeout=3), call(timeout=3)])

    def test_exit_and_marker_both_required(self):
        failed = [OK.replace('x11', 'x110'), 'not ' + OK, OK + OK, '',
                  OK.replace('xvfb-xtest', 'injected'), OK.replace('redock', 'native-close'),
                  OK.replace('physical=unverified', 'physical=ok')]
        for code, output in [(1, OK), *((0, line) for line in failed)]:
            with self.subTest(code=code, output=output), TemporaryDirectory() as folder:
                self.result(code, output)
                with self.assertRaises(RuntimeError):
                    dock.probe(Path(folder))
        self.assertEqual(self.server.wait.call_count, 1 + len(failed))

    def test_invalid_cli_never_builds(self):
        for args in [['--display', ':0'], ['--backend', 'dx12']]:
            with self.assertRaises(SystemExit):
                dock.main(args)
        self.run.assert_not_called()
        self.start.assert_not_called()


class DisplayFD(unittest.TestCase):
    def test_display_number_is_one_bounded_decimal_line(self):
        with patch.object(dock.selectors, 'DefaultSelector'), patch.object(dock.os, 'read') as read:
            for buf in (b'', b':0\n', b'2', b'-1\n', b'99999\n', b'1\n2\n'):
                read.return_value = buf
                with self.assertRaises(RuntimeError):
                    dock.display_number(read)
            read.return_value = b'102\n'
            self.assertEqual(dock.display_number(read), ':102')


if __name__ == '__main__':
    unittest.main()
