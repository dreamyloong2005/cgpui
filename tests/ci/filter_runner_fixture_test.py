"""Argument, timeout and status handling without starting a real renderer."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
from subprocess import CompletedProcess, TimeoutExpired
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import check_filter_probe as runner


class FilterRunner(unittest.TestCase):
    def setUp(self):
        self.probe = Path('probe dir') / 'lab_filter_probe'
        for context in (redirect_stderr(StringIO()), redirect_stdout(StringIO())):
            context.__enter__()
            self.addCleanup(context.__exit__, None, None, None)

    def invoke(self, *opts):
        return runner.main([str(self.probe), *opts])

    def test_vulkan_remains_default(self):
        with patch.object(runner, 'run', return_value=1) as run, patch.object(runner, 'verify') as verify:
            self.assertEqual(self.invoke('--surface', 'wayland', '--allow-software'), 1)
            label, probe, flags, check = run.call_args.args
            self.assertEqual((label, probe, flags), ('S2', self.probe, ['--allow-software']))
            with self.assertRaisesRegex(ValueError, 'layer'):
                check('no validation')
            verify.assert_not_called()
            active = 'Inserted device layer "VK_LAYER_KHRONOS_validation"'
            check(active)
            verify.assert_called_once_with(active, 'vulkan', allow_software=True, surface='wayland')

    def test_native_arguments_and_policy(self):
        for backend, system in (('dx12', 'win32'), ('metal', 'cocoa')):
            with patch.object(runner.subprocess, 'run', return_value=CompletedProcess([], 0, 'log')) as run, \
                    patch.object(runner, 'verify') as verify:
                self.assertEqual(self.invoke('--backend', backend, '--surface', system), 0)
                self.assertEqual(run.call_args.args[0], [str(self.probe.resolve()), backend])
                self.assertEqual(run.call_args.kwargs['env']['CGPUI_RENDERER'], backend)
                self.assertEqual(run.call_args.kwargs['timeout'], 60)
                verify.assert_called_once_with('log', backend, allow_software=False, surface=system)

    def test_status_and_timeout_precede_evidence(self):
        with patch.object(runner.subprocess, 'run', side_effect=[
                CompletedProcess([], 6, 'log'), TimeoutExpired('probe', 60), OSError('missing')]), \
                patch.object(runner, 'verify') as verify:
            for _ in range(3):
                self.assertEqual(self.invoke('--backend', 'metal'), 1)
            verify.assert_not_called()
        with patch.object(runner.subprocess, 'run', return_value=CompletedProcess([], 0, '')):
            self.assertEqual(self.invoke('--backend', 'metal'), 1)

    def test_incompatible_options_never_launch(self):
        with patch.object(runner.subprocess, 'run') as native, patch.object(runner, 'run') as vulkan:
            for args in (('--backend', 'metal', '--allow-software'), ('--surface', 'cocoa'),
                         ('--backend', 'dx12', '--surface', 'wayland')):
                with self.assertRaises(SystemExit) as error:
                    self.invoke(*args)
                self.assertEqual(error.exception.code, 2)
            native.assert_not_called()
            vulkan.assert_not_called()


if __name__ == '__main__':
    unittest.main()
