"""Validate the Windows trial wrapper without invoking a compiler or executing binaries."""
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import call, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import studio_msvc_build as trial
from size_tools.svg_targets import targets

OVERRIDES = ('CL', '_CL_', 'LINK', '_LINK_')
SENTINEL = 'private-launch-config'
IDENTITY = 'a' * 64


class BuildTests(unittest.TestCase):
    def setUp(self):
        self.folder = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.source = self.folder / 'source'
        self.directory = self.source / 'target/x86_64-windows-msvc/0123456789abcdef'
        self.directory.mkdir(parents=True)
        (self.directory / 'build.ninja').write_bytes(b'graph')
        self.database = [dict(directory=str(self.directory))]
        self.members, self.outputs = targets(True)
        self.configure = False
        self.mutate = lambda data: None
        self.enterContext(patch.dict(os.environ, dict.fromkeys(OVERRIDES, '') | {'MCPP_JOBS': '7'}))
        self.check = self.enterContext(patch.object(trial, 'check'))
        self.run_build = self.enterContext(patch.object(trial.subprocess, 'run', side_effect=self.process))

    def process(self, args, *, cwd, stdout, stderr, check, env, timeout):
        self.assertEqual(cwd, self.source)
        self.assertTrue(check and 0 < timeout <= 10800)
        self.assertEqual(env['MCPP_JOBS'], '1')
        self.assertEqual(os.environ['MCPP_JOBS'], '7')
        profile = args[5]
        self.assertEqual(args[:10], ['pwsh', '-NoProfile', '-File', 'scripts/dev/build.ps1',
                                    '--profile', profile, '--cache', 'local', '-j', '1'])
        options = ['--configure-only'] if self.configure else ['--message-format', 'json']
        members = ['third_party/plutovg', *self.members]
        self.assertEqual(args[10:], options + [v for member in members for v in ('-p', member)])
        self.assertEqual(len(self.outputs), 14)
        db = Path(env['MCPP_COMPILE_COMMANDS'])
        self.assertEqual(db, self.folder / profile / 'commands.json')
        db.write_bytes(json.dumps(self.database).encode())
        stderr.write(b'compiler log')
        if self.configure:
            self.assertIs(stdout, stderr)
            return subprocess.CompletedProcess(args, 0)
        self.assertEqual(stdout, subprocess.PIPE)
        (self.directory / '.ninja_log').write_bytes(b'log')
        config = dict(profile=profile, triple='x86_64-pc-windows-msvc', fingerprint='fingerprint',
                      outputDir=str(self.directory))
        artifacts = []
        for name, owner in self.outputs.items():
            path = self.directory / 'bin' / owner / (name + '.exe')
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(name.encode())
            artifacts.append(dict(name=name, kind='bin', path=str(path)))
        data = dict(status='ok', artifacts=artifacts, configuration=config, launch=dict(environment=SENTINEL))
        self.mutate(data)
        event = dict(kind='mcpp.build', mcpp=dict(version='2026.12.13.2'), data=data)
        return subprocess.CompletedProcess(args, 0, stdout=json.dumps(event).encode())

    def test_isolated_receipts_without_raw_build_events(self):
        for profile in ('release', 'ship-size', 'ship-gw', 'ship-lto', 'ship-lines'):
            with self.subTest(profile=profile):
                with patch.object(trial, 'perf_counter_ns', side_effect=[12, 98]):
                    row = trial.build(self.folder, IDENTITY, profile)
                evidence = self.folder / profile
                self.assertEqual(self.run_build.call_args.args[0][5], profile)
                self.assertEqual(self.check.call_args_list, [call(self.folder, IDENTITY)] * 2)
                self.check.reset_mock()
                self.assertEqual(row, json.loads((evidence / 'receipt.json').read_bytes()))
                self.assertEqual(row, dict(profile=profile, configure_only=False, source_sha256=IDENTITY,
                                           directory=self.directory.name, jobs=1, cache='local', wall_ns=86,
                                           commands_sha256=sha256(json.dumps(self.database).encode()).hexdigest(),
                                           graph_sha256=sha256(b'graph').hexdigest(), mcpp='2026.12.13.2',
                                           ninja_log_sha256=sha256(b'log').hexdigest(),
                                           fingerprint='fingerprint', triple='x86_64-pc-windows-msvc',
                                           programs={n: sha256(n.encode()).hexdigest() for n in self.outputs}))
                self.assertEqual((evidence / 'build.log').read_bytes(), b'compiler log')
                for path in evidence.iterdir():
                    self.assertNotIn(SENTINEL.encode(), path.read_bytes())
        with self.assertRaises(FileExistsError):
            trial.build(self.folder, IDENTITY, 'release')
        self.assertEqual(self.run_build.call_count, 5)

    def test_configuration_does_not_claim_programs(self):
        self.configure = True
        with patch.object(trial, 'parse_build', side_effect=AssertionError):
            row = trial.build(self.folder, IDENTITY, 'ship-lto', configure=True)
        self.assertTrue(row['configure_only'])
        self.assertNotIn('programs', row)
        self.assertNotIn('fingerprint', row)
        self.assertEqual(row, json.loads((self.folder / 'ship-lto/receipt.json').read_bytes()))
        self.assertEqual(self.check.call_count, 2)

    def test_overrides_and_unknown_profiles_never_run(self):
        for key in OVERRIDES:
            with patch.dict(os.environ, {key: '/MD'}), self.assertRaises(ValueError):
                trial.build(self.folder, IDENTITY, 'release')
        with self.assertRaises(ValueError):
            trial.build(self.folder, IDENTITY, 'ship-other')
        self.run_build.assert_not_called()
        self.assertFalse((self.folder / 'release').exists())

    def test_failed_build_and_mutation_do_not_publish_receipts(self):
        self.run_build.side_effect = subprocess.CalledProcessError(1, 'pwsh')
        with self.assertRaises(subprocess.CalledProcessError):
            trial.build(self.folder, IDENTITY, 'ship-size')
        self.run_build.side_effect = self.process
        self.check.side_effect = [None, ValueError('source changed')]
        with self.assertRaisesRegex(ValueError, 'source changed'):
            trial.build(self.folder, IDENTITY, 'release')
        self.assertFalse(list(self.folder.glob('*/receipt.json')))

    def test_bad_graph_directory_and_missing_database(self):
        self.configure = True
        for profile, database in (('release', []), ('ship-size', [dict(directory=str(self.folder))])):
            self.database = database
            with self.assertRaises(ValueError):
                trial.build(self.folder, IDENTITY, profile, configure=True)
            self.assertFalse((self.folder / profile / 'receipt.json').exists())

    def test_rejects_missing_duplicate_or_mismatched_artifacts(self):
        for profile, mutate in [('release', lambda d: d['artifacts'].pop()),
                                ('ship-size', lambda d: d['artifacts'].append(d['artifacts'][0])),
                                ('ship-gw', lambda d: d['configuration'].update(profile='release')),
                                ('ship-lto', lambda d: d['configuration'].update(triple='aarch64-pc-windows-msvc'))]:
            self.mutate = mutate
            with self.subTest(profile=profile), self.assertRaises(ValueError):
                trial.build(self.folder, IDENTITY, profile)
            self.assertFalse((self.folder / profile / 'receipt.json').exists())


if __name__ == '__main__':
    unittest.main()
