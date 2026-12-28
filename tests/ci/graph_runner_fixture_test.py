"""Exercise the graph CLI at a mocked subprocess boundary, never open a GPU."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
from subprocess import CompletedProcess, STDOUT, TimeoutExpired
import unittest
from unittest.mock import patch

from graph_probe_fixture_test import LAYER, evidence, probe

FILES = ['probe dir/lab_graph_probe', 'bars.cgcompute', 'tint.cgmesh', 'copy.cggraph', 'swap.cggraph']


class GraphRunner(unittest.TestCase):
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
        return probe.main([*FILES, *options])

    def command(self, backend, *flags):
        exe, *programs = (str(Path(path).resolve()) for path in FILES)
        self.assertEqual(self.run.call_args.args[0], [exe, backend, *programs, *flags])
        kwargs = self.run.call_args.kwargs
        self.assertEqual(kwargs['timeout'], 60)
        self.assertEqual(kwargs['stderr'], STDOUT)
        self.assertEqual(kwargs['env']['CGPUI_RENDERER'], backend)
        return kwargs['env']

    def test_native_and_reject_target(self):
        for backend, surface in [('dx12', 'win32'), ('vulkan', 'x11'), ('metal', 'cocoa')]:
            args = ['--backend', backend, '--surface', surface]
            prefix = LAYER if backend == 'vulkan' else ''
            for reject in (None, 'S3', 'S4', 'S5'):
                flags = ['--reject-target'] if reject else []
                options = args + (flags + [reject] if reject else [])
                log = prefix + evidence(backend, surface, reject)
                self.assertEqual(self.invoke(log, *options), 0)
                env = self.command(backend, *flags)
                if backend == 'metal':
                    self.assertEqual(env['MTL_DEBUG_LAYER'], '1')
                if backend == 'vulkan':
                    self.assertEqual(env['VK_LAYER_VALIDATE_SYNC'], '1')
                    self.assertEqual(self.invoke(log.removeprefix(LAYER), *options), 1)
                    self.assertEqual(self.invoke(log + 'SYNC-HAZARD', *options), 1)
                if backend != 'metal':
                    software = log.replace('software=0', 'software=1')
                    self.assertEqual(self.invoke(software, *options), 1)
                    self.assertEqual(self.invoke(software, *options, '--allow-software'), 0)
                    self.command(backend, *flags, '--allow-software')
                if reject:
                    self.assertEqual(self.invoke(log, *args), 1)
                    self.assertEqual(self.invoke(log, *args, '--reject-target', 'S4' if reject == 'S3' else 'S3'), 1)

    def test_status_and_timeout_precede_evidence(self):
        log = evidence('metal', 'cocoa')
        self.run.side_effect = [CompletedProcess([], 6, log), TimeoutExpired('probe', 60), OSError('missing')]
        with patch.object(probe, 'verify') as verify:
            for _ in range(3):
                self.assertEqual(self.invoke(log, '--backend', 'metal'), 1)
            verify.assert_not_called()
        self.run.side_effect = None
        self.assertEqual(self.invoke('', '--backend', 'metal'), 1)

    def test_incompatible_options_never_launch(self):
        for args in (('--backend', 'metal', '--allow-software'), ('--backend', 'metal', '--surface', 'x11'),
                     ('--backend', 'dx12', '--surface', 'wayland'), ('--surface', 'cocoa'),
                     ('--reject-target',), ('--reject-target', 'S2'), ('--reject', 'S3'), ('--recovery',)):
            with self.subTest(options=args), self.assertRaises(SystemExit) as error:
                self.invoke('', *args)
            self.assertEqual(error.exception.code, 2)
        self.run.assert_not_called()


if __name__ == '__main__':
    unittest.main()
