"""S6 external image evidence gate; no native windows, devices or executables."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import check_external_image_probe as probe

LAYER = 'INFO | LAYER: Inserted device layer "VK_LAYER_KHRONOS_validation"'
LOG = f"""{LAYER}
surface=x11 requested=vulkan actual=1 adapter=Test GPU software=0 fallback=
{LAYER}
external.rejected reason=cold-cache
external.reference frame=0 visible=1 scale=1 pixels=912 max_linear_byte_error=0
external.reference frame=37 visible=1 scale=1 pixels=912 max_linear_byte_error=1
external.rejected reason=foreign
external.rejected reason=device
external.rejected reason=alias
external.reference frame=0 visible=1 scale=1 pixels=912 max_linear_byte_error=0
external.reference frame=0 visible=1 scale=1 pixels=912 max_linear_byte_error=0
external.reference frame=0 visible=1 scale=1 pixels=912 max_linear_byte_error=0
external.reference frame=37 visible=1 scale=2 pixels=3216 max_linear_byte_error=0
external.reference frame=37 visible=1 scale=1 pixels=912 max_linear_byte_error=0
external.signal delayed=3 imports=1 uploads=1
external.reference frame=0 visible=0 scale=2 pixels=3216 max_linear_byte_error=0
external.reference frame=58 visible=1 scale=1 pixels=912 max_linear_byte_error=0
external.rejected reason=extent
external.rejected reason=format
external.rejected reason=sync
external.rejected reason=lease
external.reference frame=0 visible=1 scale=1 pixels=912 max_linear_byte_error=0
external.reference frame=66 visible=1 scale=2 pixels=4752 max_linear_byte_error=1
external.uncaptured frames=12 live=1
external.reference frame=90 visible=1 scale=1 pixels=1296 max_linear_byte_error=0
external.reference frame=0 visible=1 scale=1 pixels=1296 max_linear_byte_error=0
external.reference frame=0 visible=1 scale=1 pixels=912 max_linear_byte_error=0
external.exit live=0
external.retirement created=22 retired=22 recorded=18 errors=0
scene3d.external: Dock, publication, rejection and retirement passed
"""
RECOVERY = f"""{LAYER}
external.reference frame=5 visible=1 scale=1 pixels=912 max_linear_byte_error=0
{LAYER}
external.rejected reason=expired
external.reference frame=9 visible=1 scale=1 pixels=912 max_linear_byte_error=1
external.reference frame=5 visible=1 scale=1 pixels=912 max_linear_byte_error=0
External image recovery mode=simulated-vulkan-submit-loss adapter=Test GPU generation=1->2 expired=1 retired=5
"""


class ExternalImageValidation(unittest.TestCase):
    def test_complete_ordered_evidence(self):
        probe.check(LOG.replace('x11', 'win32').replace('\n', '\r\n'), 'win32')
        probe.check((LAYER + '\n') * 2 + LOG.replace(LAYER, ''), 'x11')
        for log, recovery in ((LOG, False), (RECOVERY, True)):
            probe.check(log, recovery=recovery)
            with self.assertRaises(ValueError):
                probe.check(log, recovery=not recovery)
            lines = log.splitlines()
            for i, line in enumerate(lines):
                for replacement in ([], [line, line]):
                    if line == LAYER and replacement:
                        continue
                    with self.subTest(line=line, replacement=replacement), self.assertRaises(ValueError):
                        probe.check('\n'.join(lines[:i] + replacement + lines[i+1:]), recovery=recovery)
            lines[-1], lines[-2] = lines[-2], lines[-1]
            with self.assertRaises(ValueError):
                probe.check('\n'.join(lines), recovery=recovery)
            for diagnostic in ('Validation Warning', 'Validation Error', 'VUID-vkCreateImageView',
                               'sync-hazard-read-after-write', 'external mismatch x=1'):
                with self.subTest(diagnostic=diagnostic), self.assertRaises(ValueError):
                    probe.check(log + diagnostic, recovery=recovery)

    def test_incorrect_metrics_or_backend(self):
        for old, new in (
                (LAYER, 'Requested VK_LAYER_KHRONOS_validation'), ('x11', 'wayland'),
                ('requested=vulkan', 'requested=dx12'), ('actual=1', 'actual=3'), ('adapter=Test GPU', 'adapter='),
                ('software=0', 'software=1'), ('fallback=', 'fallback=software'), ('frame=37', 'frame=36'),
                ('visible=0', 'visible=1'), ('scale=2', 'scale=1'), ('pixels=912', 'pixels=911'),
                ('3216', '3215'), ('4752', '4751'), ('1296', '1295'), ('error=0', 'error=0.5'), ('error=1', 'error=2'),
                ('reason=device', 'reason=foreign'), ('reason=alias', 'reason=lease'), ('reason=sync', 'reason=format'),
                ('delayed=3', 'delayed=2'), ('imports=1', 'imports=2'), ('uploads=1', 'uploads=0'),
                ('frames=12', 'frames=11'), ('live=1', 'live=0'), ('live=0', 'live=1'),
                ('created=22', 'created=21'), ('retired=22', 'retired=21'), ('recorded=18', 'recorded=17'),
                ('errors=0', 'errors=1'), ('retirement passed', 'retirement passed?')):
            with self.subTest(change=old), self.assertRaises(ValueError):
                probe.check(LOG.replace(old, new, 1), 'x11')
        for old, new in (('simulated-vulkan-submit-loss', 'dx12-test-device-removal'), ('frame=9', 'frame=5'),
                         ('expired=1', 'expired=0'), ('1->2', '1->3'), ('retired=5', 'retired=4')):
            with self.subTest(change=old), self.assertRaises(ValueError):
                probe.check(RECOVERY.replace(old, new), recovery=True)

    def test_runner_rejects_failure_or_silent_truncation(self):
        exe = Path('lab_external_image')
        with (patch('vulkan_probe.subprocess.run') as launch, patch.object(sys, 'platform', 'linux'),
              patch.dict(probe.os.environ, CGPUI_LINUX_BACKEND='x11', VK_LAYER_DISABLES='sync', VK_LAYER_ENABLES='other'),
              redirect_stdout(StringIO()), redirect_stderr(StringIO())):
            for code, output in ((1, LOG), (0, ''), (0, LOG[:-2]), (0, LOG + 'VUID-vkCmdCopyBufferToImage')):
                launch.return_value = subprocess.CompletedProcess([], code, output)
                self.assertEqual(probe.main([str(exe)]), 1)
            launch.return_value = subprocess.CompletedProcess([], 0, LOG)
            self.assertEqual(probe.main([str(exe)]), 0)
            self.assertEqual(launch.call_args.args[0], [str(exe.resolve()), 'vulkan'])
            env = launch.call_args.kwargs['env']
            self.assertEqual(env['VK_INSTANCE_LAYERS'], 'VK_LAYER_KHRONOS_validation')
            self.assertEqual(env['VK_LAYER_VALIDATE_SYNC'], '1')
            self.assertEqual(env['VK_LOADER_DEBUG'], 'layer')
            self.assertEqual(env['CGPUI_RENDERER'], 'vulkan')
            self.assertNotIn('VK_LAYER_DISABLES', env)
            self.assertNotIn('VK_LAYER_ENABLES', env)

    def test_software_and_simulated_recovery_are_explicit(self):
        software = LOG.replace('x11', 'wayland').replace('software=0', 'software=1')
        with (patch.object(probe, 'run', return_value=0) as run, patch.object(sys, 'platform', 'linux'),
              patch.dict(probe.os.environ, CGPUI_LINUX_BACKEND='wayland'), redirect_stderr(StringIO())):
            exe = 'lab_external_image'
            probe.main([exe, '--allow-software'])
            self.assertEqual(run.call_args.args[2], ['--allow-software'])
            run.call_args.args[3](software)
            with self.assertRaises(ValueError):
                run.call_args.args[3](LOG)
            probe.main([exe])
            with self.assertRaises(ValueError):
                run.call_args.args[3](software)
            with self.assertRaises(SystemExit):
                probe.main([exe, '--recovery'])
            with patch.object(sys, 'platform', 'win32'):
                with self.assertRaises(SystemExit):
                    probe.main([exe, '--recovery', '--allow-software'])
                self.assertEqual(probe.main([exe, '--recovery']), 0)
                self.assertEqual(run.call_args.args[2], ['--recovery'])
                run.call_args.args[3](RECOVERY)


if __name__ == '__main__':
    unittest.main()
