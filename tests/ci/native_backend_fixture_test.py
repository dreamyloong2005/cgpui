"""Synthetic S6 records and mocked process dispatch; no device or native window."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
from subprocess import CompletedProcess, STDOUT, TimeoutExpired
import unittest
from unittest.mock import patch

from native_validation_fixture_test import LAYER, LOG, probe

DEVICES = [('metal', 'cocoa'), ('dx12', 'win32'), ('vulkan', 'win32'), ('vulkan', 'x11'), ('vulkan', 'wayland')]
COMPLETION = ('native.completion frames=18 callbacks=66 uncaptured_frames=13 '
              'uncaptured_callbacks=49 failed=0 pending=0 ok=1\n')
EXE = 'probe dir/lab_native_probe'


def evidence(backend, surface):
    log = LOG.replace('x11', surface).replace('vulkan', backend)
    if backend != 'vulkan':
        log = log.replace(LAYER + '\n', '')
    if backend == 'metal':
        log = log.replace('native.retirement stage=reopened',
                          'native.registry first=12345 second=12345\nnative.retirement stage=reopened')
        log = log.replace('S6 native:', COMPLETION + 'S6 native:')
    return log


class NativeEvidence(unittest.TestCase):
    def test_ordered_records(self):
        for backend, surface in DEVICES:
            def check(log):
                probe.verify(log, backend, surface=surface)

            log = evidence(backend, surface).replace(LAYER + '\n', '')
            check(log.replace('\n', '\r\n'))
            lines = log.splitlines(keepends=True)
            for i, line in enumerate(lines):
                for copies in (0, 2):
                    with self.subTest(backend=backend, i=i, copies=copies), self.assertRaises(ValueError):
                        check(''.join(lines[:i] + [line] * copies + lines[i + 1:]))
                if i:
                    with self.subTest(backend=backend, swapped=i), self.assertRaises(ValueError):
                        check(''.join(lines[:i - 1] + [line, lines[i - 1]] + lines[i + 1:]))
            for tail in (log, '  native.unknown', 'other.retirement stage=empty', 'S6 recovery mode=stale',
                         '[error] native mismatch x=1', 'Validation Warning'):
                with self.assertRaises(ValueError):
                    check(log + tail)

    def test_metal_hardware_and_completions(self):
        log = evidence('metal', 'cocoa')
        for old, new in (('cocoa', 'win32'), ('actual=metal', 'actual=2'), ('requested=metal', 'requested=vulkan'),
                         ('adapter=Test GPU', 'adapter='), ('software=0', 'software=1'), ('fallback=', 'fallback=cpu'),
                         ('generation=1', 'generation=2'), ('frames=18', 'frames=17'), ('callbacks=66', 'callbacks=67'),
                         ('second=12345', 'second=12346'), ('first=12345 second=12345', 'first=0 second=0'),
                         ('uncaptured_frames=13', 'uncaptured_frames=12'),
                         ('uncaptured_callbacks=49', 'uncaptured_callbacks=48'),
                         ('failed=0', 'failed=1'), ('pending=0', 'pending=1'), ('pending=0 ok=1', 'pending=0 ok=0')):
            with self.subTest(old=old), self.assertRaises(ValueError):
                probe.verify(log.replace(old, new, 1), 'metal')
        with self.assertRaises(ValueError):
            probe.verify(log, 'metal', allow_software=True)
        for backend, surface in DEVICES[1:]:
            with self.assertRaises(ValueError):
                probe.verify(evidence(backend, surface).replace('S6 native:', COMPLETION + 'S6 native:'), backend)

    def test_device_diagnostics_override_success(self):
        for backend, surface, message in (('metal', 'cocoa', 'Metal API Validation Error'),
                                          ('metal', 'cocoa', 'MTLCommandBufferErrorTimeout'),
                                          ('metal', 'cocoa', 'failed assertion on queue'),
                                          ('dx12', 'win32', 'DXGI WARNING: invalid'),
                                          ('dx12', 'win32', 'D3D12 ERROR: invalid')):
            with self.assertRaisesRegex(ValueError, 'diagnostics'):
                probe.verify(evidence(backend, surface) + message, backend)


class NativeRunner(unittest.TestCase):
    def setUp(self):
        self.run = self.enterContext(patch('subprocess.run'))
        self.enterContext(redirect_stdout(StringIO()))
        self.enterContext(redirect_stderr(StringIO()))
        self.enterContext(patch.dict('os.environ', CGPUI_RENDERER='other', MTL_DEBUG_LAYER='0'))

    def invoke(self, log, *options):
        self.run.return_value = CompletedProcess([], 0, log)
        return probe.main([EXE, *options])

    def test_backend_runner(self):
        for backend, surface in DEVICES:
            options = ['--backend', backend, '--surface', surface]
            log = evidence(backend, surface)
            self.assertEqual(self.invoke(log, *options), 0)
            command = [str(Path(EXE).resolve()), backend]
            self.assertEqual(self.run.call_args.args[0], command)
            kwargs = self.run.call_args.kwargs
            self.assertEqual(kwargs['timeout'], 60)
            self.assertEqual(kwargs['stderr'], STDOUT)
            env = kwargs['env']
            self.assertEqual(env['CGPUI_RENDERER'], backend)
            if backend == 'metal':
                self.assertEqual(env['MTL_DEBUG_LAYER'], '1')
                self.assertEqual(self.invoke(log.replace(COMPLETION, ''), *options), 1)
            if backend == 'vulkan':
                self.assertEqual(env['VK_LAYER_VALIDATE_SYNC'], '1')
                self.assertEqual(self.invoke(log.replace(LAYER, '', 1), *options), 1)
                self.assertEqual(self.invoke(log + 'SYNC-HAZARD', *options), 1)
            software = log.replace('software=0', 'software=1')
            self.assertEqual(self.invoke(software, *options), 1)
            if backend != 'metal':
                self.assertEqual(self.invoke(software, *options, '--allow-software'), 0)
                self.assertEqual(self.run.call_args.args[0], [*command, '--allow-software'])

    def test_status_and_timeout_precede_evidence(self):
        log = evidence('metal', 'cocoa')
        self.run.side_effect = [CompletedProcess([], 5, log), TimeoutExpired('probe', 60), OSError('missing')]
        with patch.object(probe, 'verify') as verify:
            for _ in range(3):
                self.assertEqual(self.invoke(log, '--backend', 'metal'), 1)
            verify.assert_not_called()

    def test_incompatible_options_never_launch(self):
        for args in (('--backend', 'metal', '--allow-software'), ('--backend', 'metal', '--surface', 'x11'),
                     ('--backend', 'dx12', '--surface', 'wayland'), ('--surface', 'cocoa'),
                     ('--back', 'metal'), ('--recovery',), ('--wrong-target', 'metal')):
            with self.subTest(options=args), self.assertRaises(SystemExit) as error:
                self.invoke('', *args)
            self.assertEqual(error.exception.code, 2)
        self.run.assert_not_called()


if __name__ == '__main__':
    unittest.main()
