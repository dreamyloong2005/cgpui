"""H2 target and host selection. No Slang, native subprocess or GPU is used."""
from contextlib import redirect_stderr
from io import StringIO
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import live_effect_probe as probe
import preview_effect as preview


class MetalLauncherTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.enterContext(patch.object(preview, 'ROOT', self.root))
        self.enterContext(patch.object(probe, 'ROOT', self.root))
        self.enterContext(patch.object(sys, 'platform', 'darwin'))
        self.enterContext(patch.dict(os.environ, CGPUI_RENDERER='dx12', CGPUI_LINUX_BACKEND='wayland'))
        self.enterContext(redirect_stderr(StringIO()))
        self.launch = self.enterContext(patch.object(subprocess, 'run'))
        self.child = self.enterContext(patch.object(subprocess, 'Popen'))
        self.source = self.root / 'examples/component_lab/effects/progress.slang'
        self.source.parent.mkdir(parents=True)
        self.source.write_bytes(b'fixture')

    def build(self, interactive=False, triple='aarch64-apple-darwin'):
        owner, name = ('inspector', 'lab_inspector') if interactive else ('tests-devtools', 'lab_shader_probe')
        directory = self.root / 'target/aarch64-macos/0123456789abcdef'
        self.exe = directory / 'bin' / owner / name
        self.exe.parent.mkdir(parents=True)
        self.exe.write_bytes(b'fixture')
        self.exe.chmod(0o755)
        config = dict(outputDir=str(directory), profile='release', triple=triple)
        artifact = dict(name=name, kind='bin', path=str(self.exe))
        data = dict(status='ok', configuration=config, artifacts=[artifact])
        event = dict(kind='mcpp.build', mcpp=dict(version='1'), data=data)
        self.launch.side_effect = [subprocess.CompletedProcess([], 0, json.dumps(event).encode()),
                                   subprocess.CompletedProcess([], 0)]

    def check_command(self, args):
        self.assertEqual(self.launch.call_args.args[0], [sys.executable, '-B', *args, '--target', 'metal'])
        self.assertNotIn('CGPUI_RENDERER', self.launch.call_args.kwargs['env'])
        self.assertNotIn('CGPUI_LINUX_BACKEND', self.launch.call_args.kwargs['env'])

    def test_cocoa_metal_preview_and_measured_probe(self):
        self.build(interactive=True)
        self.assertEqual(preview.main(['--system', 'cocoa']), 0)
        self.check_command(['scripts/dev/watch_effect.py', str(self.source), '--inspector', str(self.exe)])
        self.build(triple='arm64-apple-macos14.0')
        self.assertEqual(preview.main(['--system', 'cocoa', '--probe', '--measure']), 0)
        self.check_command(['tests/ci/live_effect_probe.py', str(self.exe), 'metal', '--system', 'cocoa', '--measure'])

    def test_wrong_platform_or_target_never_launches(self):
        for args in ['--system x11', '--system both --probe', '--system cocoa --target vulkan']:
            with self.subTest(args=args), self.assertRaises(SystemExit):
                preview.main(args.split())
        self.launch.assert_not_called()
        self.build(triple='x86_64-pc-linux-gnu')
        with self.assertRaises(SystemExit):
            preview.main(['--system', 'cocoa', '--probe'])
        self.launch.assert_called_once()
        for args in ['metal --system wayland', 'dx12 --system cocoa', 'metal --system cocoa --target vulkan']:
            with self.subTest(args=args), self.assertRaises(SystemExit):
                probe.main(['probe', *args.split()])
        self.child.assert_not_called()

    def test_direct_probe_uses_metal_watcher_and_requires_a_verified_exit(self):
        self.child.return_value.stdout = []
        self.child.return_value.wait.return_value = 0
        with patch.object(probe, 'EffectWatch') as watch, self.assertRaisesRegex(RuntimeError, '0 steps'):
            probe.main(['probe', 'metal', '--system', 'cocoa'])
        self.assertEqual(watch.call_args.kwargs['target'], 'metal')
        self.assertEqual(self.child.call_args.args[0][1:3], ['metal', '--watch-effect'])
        self.assertNotIn('CGPUI_RENDERER', self.child.call_args.kwargs['env'])
        self.assertNotIn('CGPUI_LINUX_BACKEND', self.child.call_args.kwargs['env'])
        self.assertFalse(list(self.root.rglob('report.json')))

    def test_existing_systems_keep_dual_packages_unless_explicit(self):
        for host, args, target in [('win32', ['dx12'], None), ('linux', ['vulkan', '--system', 'x11'], None),
                                   ('win32', ['vulkan', '--target', 'vulkan'], 'vulkan')]:
            with patch.object(sys, 'platform', host), patch.object(probe, 'run') as run:
                probe.main(['probe', *args])
                self.assertEqual(run.call_args.kwargs['target'], target)

    def test_measured_mock_transcript_preserves_the_requested_target(self):
        revisions = [1, 1, 2, 3, 3, 5]
        lines = [f'step {i} revision={r} frame={i+1} other_frame={i+1} system=cocoa '
                 'pixels=ok attribution=ok trace=off software=0 Fixture' for i, r in enumerate(revisions)]
        saves = list(range(6, 56))
        lines.extend(f'present {r} {r+1} {r+1}' for r in saves)
        lines.append('diff 7 1 55 2 800 480 0 ' + '0000ffff' * 64)
        self.child.return_value.stdout = lines
        self.child.return_value.wait.return_value = 0

        def thread(*, target, daemon):
            return SimpleNamespace(start=target)

        def digest(watch, _):
            probe.time.monotonic_ns()  # This audit tick must not affect the measured interval.
            return f'{watch.revision % 2:064x}'

        observed = iter(revisions + saves + [55, 55])
        syntax = self.enterContext(patch.object(probe, 'SyntaxRejection')).return_value
        syntax.advance.side_effect = lambda watch, *_: watch
        syntax.verify_save.side_effect = digest
        with patch.object(probe, 'EffectWatch') as watcher, patch.object(probe.threading, 'Thread', thread), \
                patch.object(probe.time, 'monotonic_ns', side_effect=range(0, 150000, 1000)), patch('builtins.print'):
            watch = watcher.return_value
            watch.target = 'metal'
            watch.poll.side_effect = lambda: setattr(watch, 'revision', next(observed))
            probe.main(['probe', 'metal', '--system', 'cocoa', '--measure'])
        self.assertEqual([c.args[2] for c in syntax.advance.call_args_list], list(range(6)))
        syntax.finish.assert_called_once()
        report_path, = self.root.rglob('report.json')
        report = json.loads(report_path.read_bytes())
        timings = json.loads(report_path.with_name('timings.json').read_bytes())
        self.assertEqual((report['requested_target'], timings['requested_target']), ('metal', 'metal'))
        self.assertEqual([(s['revision'], int(s['package_sha256'], 16)) for s in timings['samples']],
                         [(r, r % 2) for r in saves])
        self.assertEqual(timings['p95_us'], 1)


if __name__ == '__main__':
    unittest.main()
