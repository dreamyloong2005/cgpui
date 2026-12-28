"""Check S4 package order, dispatch and failure policy without running a probe."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
from subprocess import CompletedProcess, STDOUT, TimeoutExpired
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import check_compute_probe as runner
from compute_validation_fixture_test import LAYER, evidence

FILES = ['probe dir/lab_compute_probe', 'programs/count.cgcompute', 'programs/weighted.cgcompute',
         'programs/bars.cgcompute']
OTHER = 'programs/other target.cgcompute'
WRONG = ['--wrong-target', OTHER]


class ComputeRunner(unittest.TestCase):
    def setUp(self):
        mock = patch('subprocess.run')
        self.run = mock.start()
        self.addCleanup(mock.stop)
        for context in (redirect_stderr(StringIO()), redirect_stdout(StringIO()),
                        patch.dict('os.environ', CGPUI_RENDERER='other', MTL_DEBUG_LAYER='0')):
            context.__enter__()
            self.addCleanup(context.__exit__, None, None, None)

    def invoke(self, log, *options):
        self.run.return_value = CompletedProcess([], 0, log)
        return runner.main([*FILES, *options])

    def command(self, backend, *flags):
        exe, *programs = (str(Path(path).resolve()) for path in FILES)
        self.assertEqual(self.run.call_args.args[0], [exe, backend, *programs, *flags])
        kwargs = self.run.call_args.kwargs
        self.assertEqual(kwargs['timeout'], 60)
        self.assertEqual(kwargs['stderr'], STDOUT)
        self.assertEqual(kwargs['env']['CGPUI_RENDERER'], backend)
        return kwargs['env']

    def test_vulkan_remains_default(self):
        log = LAYER + evidence(surface='wayland')
        with patch.object(sys, 'platform', 'linux'), patch.dict('os.environ', CGPUI_LINUX_BACKEND='wayland'):
            self.assertEqual(self.invoke(log), 0)
            env = self.command('vulkan')
            self.assertEqual(env['VK_LAYER_VALIDATE_SYNC'], '1')
            self.assertEqual(env['VK_INSTANCE_LAYERS'], 'VK_LAYER_KHRONOS_validation')
            self.assertEqual(self.invoke(evidence(surface='wayland')), 1)
            self.assertEqual(self.invoke(log + 'SYNC-HAZARD'), 1)
            self.assertEqual(self.invoke(LAYER + evidence(surface='x11')), 1)
            self.assertEqual(self.invoke(log, '--surface', 'x11'), 1)
        with patch.object(sys, 'platform', 'win32'):
            self.assertEqual(self.invoke(log), 1)
            self.assertEqual(self.invoke(LAYER + evidence(surface='win32')), 0)

    def test_native_arguments_and_policy(self):
        metal = evidence('metal', 'cocoa', wrong=True)
        self.assertEqual(self.invoke(metal, '--backend', 'metal', '--surface', 'cocoa', *WRONG), 0)
        env = self.command('metal', '--wrong-target', str(Path(OTHER).resolve()))
        self.assertEqual(env['MTL_DEBUG_LAYER'], '1')
        self.assertEqual(self.invoke(metal + 'Metal API Validation Error', '--backend', 'metal', *WRONG), 1)
        self.assertEqual(self.invoke(evidence('dx12', 'win32'), '--backend', 'dx12'), 0)
        self.command('dx12')
        for backend in ('dx12', 'vulkan'):
            args = ['--backend', backend, '--surface', 'win32']
            prefix = LAYER if backend == 'vulkan' else ''
            log = prefix + evidence(backend, 'win32', wrong=True, software=True)
            self.assertEqual(self.invoke(log, *args, *WRONG, '--allow-software'), 0)
            self.command(backend, '--allow-software', '--wrong-target', str(Path(OTHER).resolve()))
            self.assertEqual(self.invoke(log, *args, *WRONG), 1)
            self.assertEqual(self.invoke(log, *args, '--allow-software'), 1)
            self.assertEqual(self.invoke(prefix + evidence(backend, 'win32'), *args, *WRONG), 1)

    def test_status_and_timeout_precede_evidence(self):
        log = evidence('metal', 'cocoa', wrong=True)
        self.run.side_effect = [CompletedProcess([], 6, log), TimeoutExpired('probe', 60), OSError('missing')]
        with patch.object(runner, 'verify') as verify:
            for _ in range(3):
                self.assertEqual(self.invoke(log, '--backend', 'metal', *WRONG), 1)
            verify.assert_not_called()
        self.run.side_effect = None
        self.assertEqual(self.invoke('', '--backend', 'metal', *WRONG), 1)

    def test_incompatible_options_never_launch(self):
        for options in (('--backend', 'metal'), ('--backend', 'metal', '--allow-software', *WRONG),
                        ('--backend', 'metal', '--surface', 'x11', *WRONG),
                        ('--surface', 'cocoa'), ('--backend', 'dx12', '--surface', 'wayland'),
                        ('--wrong-target',), ('--wrong', OTHER), ('--recovery',)):
            with self.subTest(options=options), self.assertRaises(SystemExit) as error:
                self.invoke('', *options)
            self.assertEqual(error.exception.code, 2)
        self.run.assert_not_called()


if __name__ == '__main__':
    unittest.main()
