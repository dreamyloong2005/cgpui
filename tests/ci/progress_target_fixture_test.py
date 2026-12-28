"""Single-target launch contracts. Neither mcpp nor Slang nor a GPU is invoked."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

DEV = Path(__file__).resolve().parents[2] / 'scripts/dev'
sys.path.insert(0, str(DEV))
import probe_progress as probe


class ProgressTargets(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.enterContext(patch.object(probe, 'ROOT', self.root))
        self.enterContext(redirect_stdout(StringIO()))
        self.enterContext(redirect_stderr(StringIO()))

    def test_only_requested_backend_and_all_requested_surfaces(self):
        for platform, system, backend in [('linux', 'both', 'vulkan'), ('win32', 'win32', 'dx12'),
                                          ('win32', 'win32', 'vulkan'), ('darwin', 'cocoa', 'metal')]:
            def compile_one(args, **kwargs):
                self.assertEqual(args[-4:-1], ['--target', backend, '-o'])
                args[-1].write_bytes(b'package')

            with (patch.object(sys, 'platform', platform), patch.object(subprocess, 'run', side_effect=compile_one),
                  patch.object(probe, 'binaries', return_value=({}, dict(sha256={}))),
                  patch.object(probe, 'run', return_value=[]) as run):
                self.assertEqual(probe.main(['--system', system, '--target', backend]), 0)
            expected = ['x11', 'wayland'] if system == 'both' else [system]
            self.assertEqual([c.args[2:4] for c in run.call_args_list], [(s, backend) for s in expected])
        reports = [json.loads(p.read_text()) for p in self.root.rglob('report.json')]
        self.assertCountEqual([r['requested_target'] for r in reports], ['dx12', 'vulkan', 'vulkan', 'metal'])

    def test_invalid_target_stops_before_build(self):
        for platform, args in [('linux', 'both --target dx12'), ('win32', 'win32 --target metal'),
                               ('darwin', 'cocoa --target vulkan'), ('linux', 'x11 --target vulkan --basic')]:
            with (patch.object(sys, 'platform', platform), patch.object(probe, 'binaries', side_effect=AssertionError),
                  self.assertRaises(SystemExit)):
                probe.main(['--system', *args.split()])
        self.assertFalse((self.root / 'build').exists())

    @unittest.skipUnless(shutil.which('pwsh'), 'PowerShell 7 required')
    def test_windows_preview_forwards_one_target_or_both(self):
        folder = self.root / 'scripts/dev'
        folder.mkdir(parents=True)
        shutil.copy(DEV / 'preview_effect.ps1', folder)
        (self.root / 'fixture').write_bytes(b'')
        (folder / 'build.ps1').write_text('''
$name = if ($args -contains 'tests/devtools') { 'lab_shader_probe' } else { 'lab_inspector' }
$bin = @{ name=$name; kind='bin'; path='fixture' }
@{ kind='mcpp.build'; data=@{ status='ok'; artifacts=@($bin) } } | ConvertTo-Json -Depth 5 -Compress
''')

        def commands(options):
            stub = '$global:LASTEXITCODE=0; function python { ConvertTo-Json -InputObject @($args) -Compress }; '
            result = subprocess.run(['pwsh', '-NoProfile', '-NonInteractive', '-Command',
                                     stub + '& ./scripts/dev/preview_effect.ps1 ' + options],
                                    cwd=self.root, timeout=30, check=True, capture_output=True)
            return [json.loads(row) for row in result.stdout.splitlines()]

        self.assertEqual([c[2:] for c in commands('-Probe')], [['dx12'], ['vulkan']])
        call, = commands('-Probe -Measure -EffectTarget VULKAN')
        self.assertEqual(call[2:], ['vulkan', '--target', 'vulkan', '--measure'])
        call, = commands('-Source fixture -Live settings.json -EffectTarget dx12')
        self.assertEqual(call[4:7], ['--target', 'dx12', '--live'])
        self.assertEqual(Path(call[7]), self.root / 'settings.json')


if __name__ == '__main__':
    unittest.main()
