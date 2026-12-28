"""Linux Slang launcher wiring only: no build, display, compiler or GPU."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import preview_effect as preview


class PreviewEffectTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.enterContext(patch.object(preview, 'ROOT', self.root))
        self.enterContext(patch.object(sys, 'platform', 'linux'))
        self.enterContext(patch.dict(os.environ, CGPUI_RENDERER='dx12', CGPUI_EXIT_AFTER_FIRST_FRAME='1'))
        self.run = self.enterContext(patch.object(subprocess, 'run'))
        self.directory = self.root / 'target/x86_64-linux-gnu/0123456789abcdef'
        self.source = self.root / 'examples/component_lab/effects/progress.slang'
        self.source.parent.mkdir(parents=True)
        self.source.write_bytes(b'source')

    def fixture(self, probe=True):
        owner, name = ('tests-devtools', 'lab_shader_probe') if probe else ('inspector', 'lab_inspector')
        self.exe = self.directory / 'bin' / owner / name
        self.exe.parent.mkdir(parents=True)
        self.exe.write_bytes(b'fixture')
        self.exe.chmod(0o755)
        self.config = dict(outputDir=str(self.directory), profile='release', triple='x86_64-pc-linux-gnu')
        self.artifact = dict(name=name, kind='bin', path=str(self.exe), launch='sensitive')
        return dict(status='ok', configuration=self.config, artifacts=[self.artifact])

    def result(self, data):
        event = dict(kind='mcpp.build', mcpp=dict(version='1'), data=data)
        return subprocess.CompletedProcess([], 0, json.dumps(event).encode(), b'sensitive')

    def assert_run(self, index, system, command):
        call = self.run.call_args_list[index]
        self.assertEqual(call.args[0], [sys.executable, '-B', *command])
        self.assertEqual(call.kwargs['cwd'], self.root)
        env = call.kwargs['env']
        self.assertEqual(env['CGPUI_RENDERER'], 'vulkan')
        self.assertEqual(env['CGPUI_LINUX_BACKEND'], system)
        self.assertNotIn('CGPUI_EXIT_AFTER_FIRST_FRAME', env)

    def test_one_build_then_two_measured_probes(self):
        passed = subprocess.CompletedProcess([], 0)
        self.run.side_effect = [self.result(self.fixture()), passed, passed]
        self.assertEqual(preview.main(['--system', 'both', '--probe', '--measure', '--jobs', '4']), 0)
        self.assertEqual(self.run.call_count, 3)
        build = self.run.call_args_list[0]
        self.assertEqual(build.args[0], ['bash', 'scripts/dev/build.sh', '--release', '-p', 'tests/devtools',
                                         '-j', '4', '--message-format', 'json'])
        self.assertTrue(build.kwargs['capture_output'] and build.kwargs['check'])
        for i, system in enumerate(('x11', 'wayland'), 1):
            self.assert_run(i, system, ['tests/ci/live_effect_probe.py', str(self.exe), 'vulkan',
                                        '--system', system, '--measure'])

    def test_preview_defaults_and_optional_paths(self):
        fixture = self.result(self.fixture(False))
        custom = self.root / 'my source.slang'
        custom.write_bytes(b'custom')
        live = str(self.root / 'new file.json')
        for path, extra in [(self.source, []), (custom, ['--live', live]), (self.source, ['--target', 'vulkan'])]:
            self.run.reset_mock()
            self.run.side_effect = [fixture, subprocess.CompletedProcess([], 0)]
            source = ['--source', str(path)] if path == custom else []
            self.assertEqual(preview.main(['--system', 'wayland', *source, *extra]), 0)
            self.assertIn('examples/inspector', self.run.call_args_list[0].args[0])
            self.assert_run(1, 'wayland', ['scripts/dev/watch_effect.py', str(path), '--inspector', str(self.exe),
                                           *extra])

    def test_failed_probe_stops_both_and_propagates_exit(self):
        self.run.side_effect = [self.result(self.fixture()), subprocess.CompletedProcess([], 7)]
        self.assertEqual(preview.main(['--system', 'both', '--probe']), 7)
        self.assert_run(1, 'x11', ['tests/ci/live_effect_probe.py', str(self.exe), 'vulkan', '--system', 'x11'])

    def test_invalid_arguments_do_not_build(self):
        for args in ['--system both', '--system x11 --measure', '--system wayland --probe --live config',
                     '--system x11 --probe --source a.slang', '--system x11 --source missing.slang',
                     '--system x11 --target metal', '--system cocoa --probe',
                     '--system x11 --jobs 0', '--system x11 --jobs 17', '--system other', '']:
            with self.subTest(args=args), redirect_stderr(StringIO()), self.assertRaises(SystemExit):
                preview.main(args.split())
        self.run.assert_not_called()

    def test_empty_artifact_is_not_a_preview(self):
        fixture = self.result(self.fixture(False))
        self.exe.write_bytes(b'')
        self.run.side_effect = [fixture]
        with self.assertRaises(SystemExit):
            preview.main(['--system', 'wayland'])
        self.run.assert_called_once()

    def test_never_launch_stale_or_ambiguous_outputs_or_print_events(self):
        data = self.fixture()
        other = self.directory / 'bin/inspector' / self.exe.name
        other.parent.mkdir()
        other.write_bytes(b'old')
        other.chmod(0o755)
        bad = [data | dict(status='error'), data | dict(artifacts=[]), data | dict(artifacts=[self.artifact] * 2),
               data | dict(configuration=self.config | dict(profile='dev-lines')),
               data | dict(configuration=self.config | dict(triple='aarch64-pc-linux-gnu')),
               data | dict(artifacts=[self.artifact | dict(kind='lib')]),
               data | dict(artifacts=[self.artifact | dict(path=str(other))])]
        duplicate = self.result(data)
        duplicate.stdout += b'\n' + duplicate.stdout
        broken = subprocess.CompletedProcess([], 0, b'sensitive')
        failed = subprocess.CalledProcessError(1, ['build'], output=b'sensitive', stderr=b'sensitive')
        for result in [duplicate, broken, failed, *map(self.result, bad)]:
            self.run.reset_mock()
            self.run.side_effect = [result]
            out = StringIO()
            with redirect_stderr(out), redirect_stdout(out), self.assertRaises(SystemExit) as caught:
                preview.main(['--system', 'x11', '--probe'])
            self.assertEqual(self.run.call_count, 1)
            self.assertNotIn('sensitive', out.getvalue() + str(caught.exception))


if __name__ == '__main__':
    unittest.main()
