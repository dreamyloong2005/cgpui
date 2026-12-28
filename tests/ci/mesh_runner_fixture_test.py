"""S3 CLI and ordered evidence, using synthetic logs at the subprocess boundary."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
from subprocess import CompletedProcess, STDOUT, TimeoutExpired
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import check_mesh_probe as runner
from mesh_metal_validation_fixture_test import ALLOCATIONS, LOG, REFERENCE

LAYER = 'Inserted device layer "VK_LAYER_KHRONOS_validation"\n'
RECOVERY = ('mesh.rejected Missing Metal mesh target\n' + REFERENCE +
            'mesh.target recovered=1 renders=4 reuses=64\n' + ALLOCATIONS)


def evidence(backend, surface, wrong=False, software=False):
    name = {'dx12': 'DX12', 'vulkan': 'Vulkan', 'metal': 'Metal'}[backend]
    log = LOG if wrong else LOG.replace(RECOVERY, '')
    log = log.replace('cocoa', surface).replace('metal', backend).replace('Metal', name)
    if software:
        log = log.replace('software=0', 'software=1')
    return LAYER + log if backend == 'vulkan' else log


class MeshRunner(unittest.TestCase):
    def setUp(self):
        self.files = [Path('probe dir') / name for name in
                      ('lab_mesh_probe', 'tint.cgmesh', 'swap.cgmesh', 'other target.cgmesh')]
        self.probe, *self.programs, self.other = (str(path.resolve()) for path in self.files)
        self.wrong = ['--wrong-target', str(self.files[-1])]
        # Both native dispatch and the Vulkan layer runner use subprocess.run.
        mock = patch('subprocess.run')
        self.run = mock.start()
        self.addCleanup(mock.stop)
        for context in (redirect_stderr(StringIO()), redirect_stdout(StringIO()),
                        patch.dict('os.environ', CGPUI_RENDERER='other', MTL_DEBUG_LAYER='0')):
            context.__enter__()
            self.addCleanup(context.__exit__, None, None, None)

    def invoke(self, log, *options):
        self.run.return_value = CompletedProcess([], 0, log)
        return runner.main([*(str(p) for p in self.files[:3]), *options])

    def command(self, backend, *flags):
        self.assertEqual(self.run.call_args.args[0], [self.probe, backend, *self.programs, *flags])
        kwargs = self.run.call_args.kwargs
        self.assertEqual(kwargs['timeout'], 60)
        self.assertEqual(kwargs['stderr'], STDOUT)
        self.assertEqual(kwargs['env']['CGPUI_RENDERER'], backend)
        return kwargs['env']

    def test_vulkan_remains_default(self):
        log = evidence('vulkan', 'wayland')
        self.assertEqual(self.invoke(log), 0)
        env = self.command('vulkan')
        self.assertEqual(env['VK_INSTANCE_LAYERS'], 'VK_LAYER_KHRONOS_validation')
        self.assertEqual(env['VK_LAYER_VALIDATE_SYNC'], '1')
        self.assertEqual(self.invoke(log.removeprefix(LAYER)), 1)
        self.assertEqual(self.invoke(log + 'SYNC-HAZARD-READ-AFTER-WRITE\n'), 1)
        self.assertEqual(self.invoke(log, '--surface', 'x11'), 1)

    def test_native_arguments_and_policy(self):
        self.assertEqual(self.invoke(evidence('dx12', 'win32'), '--backend', 'dx12'), 0)
        self.command('dx12')
        self.assertEqual(self.invoke(LOG, '--backend', 'metal', '--surface', 'cocoa', *self.wrong), 0)
        env = self.command('metal', '--wrong-target', self.other)
        self.assertEqual(env['MTL_DEBUG_LAYER'], '1')
        self.assertEqual(self.invoke(LOG + 'Metal API Validation Error\n', '--backend', 'metal', *self.wrong), 1)

    def test_optional_wrong_target_and_software(self):
        for backend, surface in (('dx12', 'win32'), ('vulkan', 'x11')):
            args = ['--backend', backend, '--surface', surface]
            log = evidence(backend, surface, wrong=True, software=True)
            self.assertEqual(self.invoke(log, *args, *self.wrong, '--allow-software'), 0)
            self.command(backend, '--allow-software', '--wrong-target', self.other)
            self.assertEqual(self.invoke(log, *args, *self.wrong), 1)
            self.assertEqual(self.invoke(log, *args, '--allow-software'), 1)
            normal = evidence(backend, surface)
            self.assertEqual(self.invoke(normal, *args, *self.wrong), 1)
            self.assertEqual(self.invoke(normal, *args, '--allow-software'), 0)
            self.command(backend, '--allow-software')

    def test_status_and_timeout_precede_evidence(self):
        args = ['--backend', 'metal', *self.wrong]
        self.run.side_effect = [CompletedProcess([], 6, LOG), TimeoutExpired('probe', 60), OSError('missing')]
        with patch.object(runner, 'verify') as verify:
            for _ in range(3):
                self.assertEqual(self.invoke(LOG, *args), 1)
            verify.assert_not_called()
        self.run.side_effect = None
        self.assertEqual(self.invoke('', *args), 1)

    def test_incompatible_options_never_launch(self):
        for options in (('--backend', 'metal'), ('--backend', 'metal', '--allow-software', *self.wrong),
                        ('--backend', 'metal', '--surface', 'win32', *self.wrong),
                        ('--surface', 'cocoa'), ('--backend', 'dx12', '--surface', 'wayland'),
                        ('--wrong-target',), ('--recovery',)):
            with self.subTest(options=options), self.assertRaises(SystemExit) as error:
                self.invoke(LOG, *options)
            self.assertEqual(error.exception.code, 2)
        self.run.assert_not_called()


if __name__ == '__main__':
    unittest.main()
