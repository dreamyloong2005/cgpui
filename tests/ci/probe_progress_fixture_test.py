"""Progress launcher checks with temporary outputs. No native renderer or build required."""
from contextlib import redirect_stderr, redirect_stdout
from hashlib import sha256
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
import probe_progress as probe
from progress_report_fixture_test import CASES, REJECTED
from progress_timings_fixture_test import transcript


class LauncherTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.enterContext(patch.object(probe, 'ROOT', self.root))
        self.enterContext(patch.dict(os.environ, CGPUI_RENDERER='dx12', CGPUI_EXIT_AFTER_FIRST_FRAME='1'))
        self.enterContext(redirect_stdout(StringIO()))
        self.enterContext(redirect_stderr(StringIO()))
        self.call = self.enterContext(patch.object(subprocess, 'run'))
        self.enterContext(patch.object(sys, 'platform', 'linux'))
        directory = self.root / 'target/x86_64-linux-gnu/0123456789abcdef'
        self.config = dict(outputDir=str(directory), triple='x86_64-pc-linux-gnu', profile='release')
        self.artifacts = []
        for name, owner in probe.OWNERS.items():
            exe = directory / 'bin' / owner / name
            exe.parent.mkdir(parents=True, exist_ok=True)
            exe.write_bytes(b'fixture')
            exe.chmod(0o755)
            self.artifacts.append(dict(name=name, kind='bin', path=str(exe), launch='private'))

    def build(self):
        data = dict(status='ok', configuration=self.config, artifacts=self.artifacts)
        event = dict(kind='mcpp.build', mcpp=dict(version='fixture'), data=data)
        return subprocess.CompletedProcess([], 0, json.dumps(event).encode(), b'private')

    def result(self, case, system='wayland', stderr=None):
        text = CASES[case].replace('wayland', system)
        if stderr is None:
            stderr = REJECTED if case in ('combined', 'live') else ''
        return subprocess.CompletedProcess([], 0, text.encode(), stderr.encode())

    def test_one_build_one_package_two_complete_runs(self):
        cases = ['observation', 'capture', 'live', 'effect', 'combined']
        results = iter(self.result(c, s) for s in ('x11', 'wayland') for c in cases)

        def launch(args, **kwargs):
            if args[0] == 'bash':
                return self.build()
            if args[0] == sys.executable:
                args[-1].write_bytes(b'package')
                for entry in self.artifacts:
                    Path(entry['path']).write_bytes(b'other build')
                return subprocess.CompletedProcess([], 0)
            self.assertEqual(args[0].read_bytes(), b'fixture')
            return next(results)

        self.call.side_effect = launch
        self.assertEqual(probe.main(['--system', 'both', '--jobs', '3']), 0)
        build, pack, *runs = self.call.call_args_list
        self.assertIn('scripts/dev/build.sh', build.args[0])
        self.assertIn('scripts/dev/pack_effect.py', pack.args[0])
        self.assertNotIn('--target', pack.args[0])
        for i, call in enumerate(runs):
            env = call.kwargs['env']
            self.assertNotIn('CGPUI_EXIT_AFTER_FIRST_FRAME', env)
            self.assertEqual(env['CGPUI_RENDERER'], 'vulkan')
            self.assertEqual(env['CGPUI_LINUX_BACKEND'], 'wayland' if i >= 5 else 'x11')
            self.assertTrue(call.kwargs['check'] and call.kwargs['timeout'])
            if i % 5 == 4:
                self.assertEqual(call.args[0][2:], ['--effect', pack.args[0][-1]])
        report, = self.root.rglob('report.json')
        text = report.read_text()
        self.assertNotIn('private', text)
        self.assertNotIn('/tmp/', text)
        hashes = json.loads(text)['sha256']
        self.assertEqual(hashes['lab_live_probe'], sha256(b'fixture').hexdigest())
        self.assertEqual(hashes['progress.cgeffect'], sha256(b'package').hexdigest())
        self.assertEqual([row['case'] for row in json.loads(text)['checks']], cases * 2)
        self.assertEqual(json.loads(text)['requested_target'], 'dual')

    def test_basic_excludes_compilation_and_effect_checks(self):
        self.artifacts.pop()
        self.call.side_effect = [self.build(), *(self.result(c) for c in ('observation', 'capture', 'live'))]
        self.assertEqual(probe.main(['--system', 'wayland', '--basic']), 0)
        self.assertEqual(self.call.call_count, 4)
        report, = self.root.rglob('report.json')
        self.assertTrue(json.loads(report.read_text())['basic'])
        self.assertIsNone(json.loads(report.read_text())['requested_target'])

    def test_measure_live_only_times_the_plain_reload(self):
        live = self.result('live')
        live.stdout += '\n'.join(transcript()).encode()
        self.call.side_effect = [self.build(), self.result('observation'), self.result('capture'), live]
        self.assertEqual(probe.main(['--system', 'wayland', '--basic', '--measure-live']), 0)
        self.assertEqual(self.call.call_args_list[-1].args[0][1:], ['vulkan', '--measure'])
        report, = self.root.rglob('report.json')
        self.assertEqual(json.loads(report.read_text())['checks'][2]['timing']['p95_us'], 1047)

    def test_capture_error_on_zero_exit_stops_before_report(self):
        self.call.side_effect = [self.build(), self.result('observation'),
                                 self.result('capture', stderr='capture 0 status=0\n')]
        with self.assertRaises(ValueError):
            probe.main(['--system', 'wayland', '--basic'])
        self.assertFalse(list(self.root.rglob('report.json')))

    def test_nonzero_exit_or_timeout_never_yields_partial_evidence(self):
        for failure in (subprocess.CalledProcessError(4, [], b'incomplete', b'private'),
                        subprocess.TimeoutExpired([], 40)):
            self.call.side_effect = [self.build(), self.result('observation'), failure]
            with self.assertRaises(SystemExit) as error:
                probe.main(['--system', 'wayland', '--basic'])
            self.assertIn('wayland/vulkan/capture', str(error.exception))
            self.assertNotIn('private', str(error.exception))
            self.assertFalse(list(self.root.rglob('report.json')))

    def test_build_must_match_host_and_be_unambiguous(self):
        self.artifacts.append(self.artifacts[0])
        duplicate = self.build()
        self.artifacts.pop()
        self.config['triple'] = 'aarch64-apple-darwin'
        self.call.side_effect = [duplicate, self.build()]
        for _ in range(2):
            with self.assertRaises(SystemExit):
                probe.main(['--system', 'x11'])
        self.assertEqual(self.call.call_count, 2)

    def test_invalid_arguments_do_not_build(self):
        for args in ('', '--system win32', '--system wayland --jobs 0', '--system both --jobs 17'):
            with self.assertRaises(SystemExit):
                probe.main(args.split())
        with patch.object(sys, 'platform', 'darwin'), self.assertRaises(SystemExit):
            probe.main(['--system', 'wayland'])
        self.call.assert_not_called()


if __name__ == '__main__':
    unittest.main()
