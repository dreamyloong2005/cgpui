"""S6 external Metal runner policy. All records and process results are synthetic."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
from subprocess import CompletedProcess, STDOUT, TimeoutExpired
import sys
import unittest
from unittest.mock import patch

from external_image_validation_fixture_test import LOG, RECOVERY
from external_queue_validation_fixture_test import BLOCKED, HIDDEN, LINUX, PASSED, RETIRED
import check_metal_external_probe as probe

DEVICE = 'surface=cocoa requested=metal actual=metal adapter=Test GPU generation=1 software=0 fallback=\n'
COMPLETION = ('external.completion frames=20 images=20 uncaptured_frames=14 '
              'uncaptured_images=14 failed=0 pending=0 ok=1\n')
QUEUE_DONE = ('external.completion frames=2 images=2 uncaptured_frames=1 '
              'uncaptured_images=1 failed=0 pending=0 ok=1\n')
BASE = (DEVICE + LOG[LOG.index('external.rejected reason=cold-cache'):]
        .replace('reason=device', 'reason=hot-cache').replace('frames=12 live=1', 'frames=12')
        .replace('created=22 retired=22', 'created=23 retired=23')
        .replace('external.reference frame=66', 'external.registry first=481 second=481\nexternal.reference frame=66')
        .replace('scene3d.external:', COMPLETION + 'scene3d.external:'))
QUEUE = DEVICE + BLOCKED.format(timeout='') + HIDDEN + RETIRED + QUEUE_DONE + PASSED
EXE = 'probe dir/lab_metal_external_probe'


class MetalExternalEvidence(unittest.TestCase):
    def test_exact_sequence_in_each_mode(self):
        for queue, log in ((False, BASE), (True, QUEUE)):
            probe.check(log.replace('\n', '\r\n'), queue=queue)
            probe.check('Metal API Validation Enabled\n' + log, queue=queue)
            lines = log.splitlines(keepends=True)
            for i, line in enumerate(lines):
                for copies in (0, 2):
                    with self.subTest(queue=queue, index=i, copies=copies), self.assertRaises(ValueError):
                        probe.check(''.join(lines[:i] + [line] * copies + lines[i+1:]), queue=queue)
                if i and lines[i-1] != line:
                    with self.subTest(queue=queue, swapped=i), self.assertRaises(ValueError):
                        probe.check(''.join(lines[:i-1] + [line, lines[i-1]] + lines[i+1:]), queue=queue)
            for wrong in (LOG, LINUX, RECOVERY, BASE if queue else QUEUE, log + log, BASE + QUEUE):
                with self.assertRaises(ValueError):
                    probe.check(wrong, queue=queue)

    def test_hardware_and_diagnostics(self):
        for bad in ('first=0 second=0', 'first=481 second=482', 'first=481 second=0481'):
            with self.assertRaises(ValueError):
                probe.check(BASE.replace('first=481 second=481', bad))
        for queue, log in ((False, BASE), (True, QUEUE)):
            for backend in ('dx12', 'vulkan'):
                with self.assertRaises(ValueError):
                    probe.check(log, backend, queue=queue)
            for old, new in (('cocoa', 'win32'), ('requested=metal', 'requested=vulkan'), ('actual=metal', 'actual=2'),
                             ('adapter=Test GPU', 'adapter='), ('generation=1', 'generation=2'), ('software=0', 'software=1'),
                             ('fallback=', 'fallback=dx12'), ('pixels=912', 'pixels=911'), ('scale=2', 'scale=1'),
                             ('error=1', 'error=2'), ('visible=0', 'visible=1'), ('error=0', 'error=0.5')):
                with self.subTest(queue=queue, old=old), self.assertRaises(ValueError):
                    probe.check(log.replace(old, new, 1), queue=queue)
            for extra in ('Metal API Validation Error', 'MTLCommandBufferErrorTimeout', 'failed assertion',
                          'VUID-vkQueueSubmit', 'native.uncaptured frames=12', 'Queue 95: pending()',
                          'External image recovery mode=other', 'external mismatch x=1', '  external.rejected stale'):
                with self.subTest(queue=queue, extra=extra), self.assertRaises(ValueError):
                    probe.check(log + extra, queue=queue)

    def test_retirement_and_gpu_completion(self):
        for queue, log, completion, fields in (
                (False, BASE, COMPLETION, ('reason=hot-cache', 'reason=sync', 'delayed=3', 'imports=1', 'uploads=1',
                                           'frames=12', 'frame=90', 'live=0', 'created=23', 'retired=23', 'recorded=18')),
                (True, QUEUE, QUEUE_DONE, ('reason=queue-alias', 'blocked_frames=3', 'resize=1', 'watchdog=0',
                                           'frame=173', 'created=1', 'retired=1', 'recorded=1'))):
            for item in (*fields, 'errors=0', *completion.split()[1:]):
                with self.subTest(queue=queue, field=item), self.assertRaises(ValueError):
                    probe.check(log.replace(item, item + '0', 1), queue=queue)
            with self.assertRaises(ValueError):
                probe.check(log.replace(completion, COMPLETION if queue else QUEUE_DONE), queue=queue)


class MetalExternalRunner(unittest.TestCase):
    def setUp(self):
        self.run = self.enterContext(patch('subprocess.run'))
        self.enterContext(redirect_stdout(StringIO()))
        self.enterContext(redirect_stderr(StringIO()))
        self.enterContext(patch.object(sys, 'platform', 'darwin'))
        self.enterContext(patch.dict('os.environ', CGPUI_RENDERER='other', MTL_DEBUG_LAYER='0'))

    def test_hardware_only_runner(self):
        for options, log in (([], BASE), (['--queue'], QUEUE)):
            self.run.return_value = CompletedProcess([], 0, log)
            self.assertEqual(probe.main([EXE, *options]), 0)
            self.assertEqual(self.run.call_args.args[0], [str(Path(EXE).resolve()), 'metal', *options])
            kwargs = self.run.call_args.kwargs
            self.assertEqual(kwargs['env']['CGPUI_RENDERER'], 'metal')
            self.assertEqual(kwargs['env']['MTL_DEBUG_LAYER'], '1')
            self.assertEqual(kwargs['timeout'], 60)
            self.assertEqual(kwargs['stderr'], STDOUT)
            for status, output in ((7, log), (0, ''), (0, log[:-2]), (0, BASE if options else QUEUE)):
                self.run.return_value = CompletedProcess([], status, output)
                self.assertEqual(probe.main([EXE, *options]), 1)
        self.run.side_effect = [TimeoutExpired('probe', 60), OSError('missing')]
        for _ in range(2):
            self.assertEqual(probe.main([EXE]), 1)

    def test_incompatible_options_never_launch(self):
        for extra in ('--allow-software', '--recovery', '--dx12', '--pressure', '--que'):
            with self.assertRaises(SystemExit):
                probe.main([EXE, extra])
        for platform in ('linux', 'win32'):
            with patch.object(sys, 'platform', platform), self.assertRaises(SystemExit):
                probe.main([EXE, '--queue'])
        self.run.assert_not_called()


if __name__ == '__main__':
    unittest.main()
