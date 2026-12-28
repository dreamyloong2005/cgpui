"""Synthetic Dock placement logs and mocked launches; no native windows or physical evidence."""
from contextlib import redirect_stderr, redirect_stdout
from hashlib import sha256
from io import StringIO
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import check_dock_placement as runner
from dock_placement_events import check, STATES

LANES = (('win32', 'win32', 'dx12'), ('win32', 'win32', 'vulkan'),
         ('linux', 'x11', 'vulkan'), ('darwin', 'cocoa', 'metal'))
GPU = 'Test GPU™ (A)'
POSITION = 'dock.placement normal_position=unchanged\n'


def log(system, backend, state):
    rows = [f'dock.placement system={system} backend={backend} target={state} physical=unverified',
            f'dock.placement adapter={GPU} software=0']
    rows.append('dock.placement observed=target reload=' + ('immediate' if state == 'normal' else 'deferred'))
    if state != 'normal':
        if system == 'win32' and state in ('minimized', 'maximized'):
            rows.append(POSITION.rstrip())
        rows.append('dock.placement held=restore requesting=normal')
    rows.append(f'dock.placement ok target={state} returned=normal reuse=ok bounds=ok '
                'viewport=ok tabs=5+1 undo=ok physical=unverified')
    return '\n'.join(rows) + '\n'


class DockPlacementEvidence(unittest.TestCase):
    def test_ordered_state_logs(self):
        self.assertEqual(STATES, ('normal', 'minimized', 'maximized', 'fullscreen'))
        for _, system, backend in LANES:
            for state in STATES:
                args = system, backend, state
                text = log(*args)
                self.assertEqual(check(text.replace('\n', '\r\n'), *args), GPU)
                rows = text.splitlines(keepends=True)
                for i, row in enumerate(rows):
                    for copies in (0, 2):
                        with self.subTest(args=args, i=i, copies=copies), self.assertRaises(ValueError):
                            check(''.join(rows[:i] + [row] * copies + rows[i+1:]), *args)
                    if i:
                        with self.subTest(args=args, swapped=i), self.assertRaises(ValueError):
                            check(''.join(rows[:i-1] + [row, rows[i-1]] + rows[i+1:]), *args)
                if POSITION not in rows:
                    with self.assertRaises(ValueError):
                        check(''.join(rows[:3] + [POSITION] + rows[3:]), *args)

    def test_invalid_evidence(self):
        args = 'win32', 'dx12', 'minimized'
        text = log(*args)
        for old, new in (('\n', '\r'), ('\n', '\v'), ('win32', 'x11'), ('dx12', 'metal'), ('target=minimized', 'target=normal'),
                         ('software=0', 'software=1'), ('deferred', 'immediate'), ('unchanged', 'changed'),
                         ('held=restore', 'held=fit'), ('returned=normal', 'returned=maximized'),
                         ('tabs=5+1', 'tabs=6'), ('physical=unverified', 'physical=verified'),
                         *((GPU, bad) for bad in ('', ' ', 'A=B', 'A\0B', 'extra software=0')),
                         *((field + '=ok', field + '=failed') for field in ('reuse', 'bounds', 'viewport', 'undo'))):
            with self.subTest(old=old, new=new), self.assertRaises(ValueError):
                check(text.replace(old, new, 1), *args)
        for extra in ('\n', text, 'diagnostic\n', 'dock.placement failed\n', 'dock.placement.batch ok\n'):
            with self.assertRaises(ValueError):
                check(text + extra, *args)
        for invalid in (('wayland', 'vulkan', 'normal'), ('win32', 'metal', 'normal'), ('x11', 'vulkan', 'other')):
            with self.assertRaises(ValueError):
                check(log(*invalid), *invalid)


class DockPlacementRunner(unittest.TestCase):
    def setUp(self):
        self.exe = Path(self.enterContext(TemporaryDirectory())) / 'mock placement.exe'
        self.exe.write_bytes(b'first')
        self.launch = self.enterContext(patch.object(runner.subprocess, 'run'))
        self.errors = self.enterContext(redirect_stderr(StringIO()))
        self.enterContext(patch.dict(os.environ, CGPUI_RENDERER='other', CGPUI_LINUX_BACKEND='wayland'))

    def invoke(self, platform, backend, status):
        with patch.object(sys, 'platform', platform), redirect_stdout(StringIO()) as out:
            self.assertEqual(runner.main([str(self.exe), '--backend', backend]), status)
        if status:
            self.assertNotIn('dock.placement.batch', out.getvalue())
        return out.getvalue()

    def test_platform_commands_and_scope(self):
        for platform, system, backend in LANES:
            self.launch.reset_mock()
            logs = [log(system, backend, state) for state in STATES]
            self.launch.side_effect = [subprocess.CompletedProcess([], 0, text.replace('\n', '\r\n').encode()) for text in logs]
            env = dict(os.environ, CGPUI_RENDERER=backend)
            if system == 'x11':
                env['CGPUI_LINUX_BACKEND'] = 'x11'
            output = self.invoke(platform, backend, 0)
            self.assertEqual(self.launch.call_count, 4)
            for call, state in zip(self.launch.call_args_list, STATES):
                self.assertEqual(call.args, ([str(self.exe.resolve()), backend, system, state],))
                self.assertEqual(call.kwargs, dict(env=env, timeout=45, stdin=subprocess.DEVNULL,
                                 stdout=subprocess.PIPE, stderr=subprocess.STDOUT))
            self.assertEqual(os.environ['CGPUI_RENDERER'], 'other')
            self.assertEqual(os.environ['CGPUI_LINUX_BACKEND'], 'wayland')
            self.assertEqual(output, ''.join(logs) + f'dock.placement.batch sha256={sha256(b"first").hexdigest()}\n'
                             f'dock.placement.batch ok system={system} backend={backend} states=4 physical=unverified\n')

    def test_fail_fast_without_success(self):
        valid = [subprocess.CompletedProcess([], 0, log('x11', 'vulkan', state).encode()) for state in STATES]
        for i, result in enumerate(valid):
            failures = [subprocess.CompletedProcess([], 4, result.stdout), OSError('missing'),
                        subprocess.TimeoutExpired('probe', 45, output=b'partial stage\xe2'),
                        subprocess.CompletedProcess([], 0, result.stdout[:-1]),
                        subprocess.CompletedProcess([], 0, result.stdout.replace(b'\n', b'\r')),
                        subprocess.CompletedProcess([], 0, result.stdout.replace(GPU.encode(), b'A\xff')),
                        subprocess.CompletedProcess([], 0, result.stdout + b'err')]
            if i:
                failures.append(subprocess.CompletedProcess([], 0, result.stdout.replace(GPU.encode(), b'GPU B')))
            for failure in failures:
                with self.subTest(state=STATES[i], failure=failure):
                    self.launch.reset_mock()
                    self.launch.side_effect = valid[:i] + [failure]
                    self.assertNotIn('partial stage', self.invoke('linux', 'vulkan', 1))
                    self.assertEqual(self.launch.call_count, i + 1)
        self.assertIn('partial stage', self.errors.getvalue())

    def test_executable_identity(self):
        def changed(command, **kwargs):
            if command[-1] == 'maximized':
                self.exe.write_bytes(b'other')
            return subprocess.CompletedProcess(command, 0, log('cocoa', 'metal', command[-1]).encode())
        self.launch.side_effect = changed
        with patch.object(runner, 'digest', side_effect=['first', 'first', 'first', 'other']):
            self.invoke('darwin', 'metal', 1)
            self.assertEqual(self.launch.call_count, 1)
        self.launch.reset_mock()
        self.invoke('darwin', 'metal', 1)
        self.assertEqual(self.launch.call_count, 3)
        self.launch.reset_mock()
        self.exe = self.exe.with_name('missing')
        self.invoke('darwin', 'metal', 1)
        self.exe = self.exe.parent
        self.invoke('darwin', 'metal', 1)
        self.launch.assert_not_called()

    def test_incompatible_options_never_launch(self):
        for platform, backend in (('win32', 'metal'), ('linux', 'dx12'), ('linux', 'metal'),
                                  ('darwin', 'vulkan'), ('darwin', 'dx12'), ('other', 'vulkan')):
            with patch.object(sys, 'platform', platform), self.assertRaises(SystemExit):
                runner.main([str(self.exe), '--backend', backend])
        for options in ([], ['--back', 'dx12'], ['--backend', 'other'], ['--backend', 'dx12', '--allow-software'],
                        ['--backend', 'vulkan', '--system', 'x11'], ['--backend', 'dx12', '--state', 'normal']):
            with patch.object(sys, 'platform', 'win32'), self.assertRaises(SystemExit):
                runner.main([str(self.exe), *options])
        self.launch.assert_not_called()


if __name__ == '__main__':
    unittest.main()
