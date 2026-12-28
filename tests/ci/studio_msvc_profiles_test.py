"""Exercise the Windows profile CLI's evidence and launch gates with offline fixtures."""
from hashlib import sha256
import json
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import studio_msvc_profiles as cli
from size_tools.studio_links import NAMES
from size_tools.svg_targets import targets


class ProfileTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.out = self.root / 'experiment'
        self.windows = self.out / 'windows'
        self.names = targets(True)[1]
        for tool in ('cl.exe', 'link.exe', 'dumpbin.exe'):
            (self.root / tool).write_bytes(tool.encode())
        self.enterContext(patch.object(cli, 'os', SimpleNamespace(name='nt')))
        self.enterContext(patch.dict(os.environ, LIB='sdk'))
        self.enterContext(patch.object(cli.studio_maps.shutil, 'which', return_value=str(self.root / 'dumpbin.exe')))
        self.enterContext(patch('builtins.print'))
        self.fixtures = self.enterContext(patch.object(cli, 'fixtures'))
        self.enterContext(patch.object(cli, 'prepare', side_effect=lambda f, *, scratch_build: f.mkdir() or 'identity'))
        self.build = self.enterContext(patch.object(cli, 'build', side_effect=self.compile))
        self.inspect = self.enterContext(patch.object(cli, 'inspect', side_effect=self.inspect_build))
        self.stage = self.enterContext(patch.object(cli.comparison, 'stage', side_effect=self.stage_images))
        self.runtime = self.enterContext(patch('size_tools.studio_msvc_runtime.verify_runtime', return_value={}))
        self.hook = lambda: None

    def compile(self, folder, identity, profile, *, configure):
        (folder / profile).mkdir()
        row = dict(profile=profile, configure_only=configure, source_sha256=identity, jobs=1, cache='local',
                   commands_sha256=profile, graph_sha256=profile, directory=profile)
        if not configure:
            programs = {n: sha256((n + profile).encode()).hexdigest() for n in self.names}
            row.update(mcpp='version', triple='x86_64-pc-windows-msvc', programs=programs)
        return row

    def inspect_build(self, folder, identity, profile, receipt, linker, *, configure):
        self.assertEqual((folder, identity, profile), (self.out, 'identity', receipt['profile']))
        self.assertEqual(configure, receipt['configure_only'])
        names = NAMES[1:] if configure else self.names
        if self.inspect.call_count == len(cli.PROFILES):
            self.hook()
        return dict(build=receipt, tools_sha256=cli.tool_ids(linker), languages={'.cpp': 20, '.c': 1},
                    all_commands_sha256='all', selected_commands_sha256='selected',
                    links_sha256=dict.fromkeys(names, 'link'), unique_objects=20, references=42)

    def stage_images(self, folder, profile, row, linker):
        dest = folder / 'windows' / profile
        dest.mkdir(parents=True)
        items = {}
        for name in self.names:
            path = dest / (name + '.exe')
            path.write_bytes((name + profile).encode())
            stamp = row['build']['programs'][name]
            pe = dict(direct_imports=['user32.dll'], sections=[dict(name='.text', file_bytes=40)], other_file_bytes=10)
            items[name] = dict(exe_sha256=stamp, exe_bytes=50, exe_zip_bytes=40, normalized_zip_bytes=40, pe=pe)
        return items

    def test_configuration_only_no_binary_claims(self):
        cli.run(self.out, configure=True)
        self.assertEqual(self.build.call_count, 4)
        self.assertEqual(self.inspect.call_count, 8)
        self.stage.assert_not_called()
        self.runtime.assert_not_called()
        self.fixtures.assert_not_called()
        report = json.loads((self.out / 'configuration.json').read_bytes())
        self.assertTrue(report['configure_only'])
        self.assertFalse(report['release_accepted'])
        self.assertEqual(set(report['runs']), set(cli.PROFILES))
        self.assertNotIn('programs', report)
        self.assertFalse(any((self.out / n).exists() for n in ('profiles.json', 'runtime.json', 'windows')))

    def test_full_build_does_not_imply_runtime(self):
        cli.run(self.out)
        self.assertEqual(json.loads((self.out / 'profiles.json').read_bytes())['package'], cli.comparison.PACKAGE)
        self.assertFalse((self.out / 'runtime.json').exists())
        self.runtime.assert_not_called()
        self.fixtures.assert_not_called()

    def test_runtime_checks_all_profiles_before_launch_and_binds_exact_report(self):
        def playback(folder, programs):
            self.assertEqual(folder, self.windows)
            self.assertEqual(self.inspect.call_count, 8)
            self.assertEqual(programs, json.loads((self.out / 'profiles.json').read_bytes())['programs'])
            return dict(physical_input=False)
        self.runtime.side_effect = playback
        with patch.object(cli.studio_msvc_playback, 'measure', return_value={}) as measure:
            cli.run(self.out, runtime=True, timing='quick')
        measure.assert_called_once()
        timing = json.loads((self.out / 'timing.json').read_bytes())
        self.assertEqual(timing['runtime_sha256'], cli.digest(self.out / 'runtime.json'))
        self.assertEqual(timing['profiles_sha256'], cli.digest(self.out / 'profiles.json'))
        self.fixtures.assert_called_once()
        self.assertEqual([c.args[2] for c in self.build.call_args_list], list(cli.PROFILES))
        self.assertEqual(self.stage.call_count, 4)
        self.runtime.assert_called_once()
        report = json.loads((self.out / 'runtime.json').read_bytes())
        self.assertEqual(report['profiles_sha256'], cli.digest(self.out / 'profiles.json'))
        self.assertFalse(report['physical_input'])

    def test_old_result_and_incompatible_modes_fail_before_build(self):
        with self.assertRaises(ValueError):
            cli.run(self.out, timing='quick')
        with self.assertRaises(ValueError):
            cli.run(self.out, configure=True, runtime=True)
        self.out.mkdir()
        path = self.out / 'profiles.json'
        path.write_bytes(b'not a trusted report')
        with self.assertRaises(FileExistsError):
            cli.run(self.out, runtime=True)
        self.assertEqual(path.read_bytes(), b'not a trusted report')
        self.fixtures.assert_not_called()
        self.build.assert_not_called()
        self.runtime.assert_not_called()

    def test_recheck_earlier_profile_even_when_individual_builds_succeeded(self):
        def changed(*args, **kwargs):
            row = self.inspect_build(*args, **kwargs)
            if self.inspect.call_count == 5:
                row['object_bytes'] = 1
            return row
        self.inspect.side_effect = changed
        with self.assertRaisesRegex(ValueError, 'Build evidence changed'):
            cli.run(self.out, runtime=True)
        self.runtime.assert_not_called()
        self.assertFalse((self.out / 'profiles.json').exists())

    def test_tool_change_or_verified_report_replacement_prevents_publication(self):
        for label, message in (('tool', 'Changed MSVC tools'), ('receipt', 'Changed profile report')):
            self.out = self.root / label
            path = self.root / 'cl.exe' if label == 'tool' else self.out / 'release/verified.json'
            self.hook = lambda target=path: target.write_bytes(b'changed')
            self.inspect.reset_mock()
            with self.subTest(path=path), self.assertRaisesRegex(ValueError, message):
                cli.run(self.out, runtime=True)
            self.assertFalse((self.out / 'profiles.json').exists())
        self.runtime.assert_not_called()

    def test_failed_playback_or_drift_cannot_publish_runtime(self):
        for key in ('failure', 'profiles.json', 'windows/release/lab_studio.exe'):
            self.out = self.root / key.split('/')[0]
            def playback(folder, programs, key=key):
                if key == 'failure':
                    raise ValueError('incomplete probe')
                (self.out / key).write_bytes(b'changed')
                return {}
            self.runtime.side_effect = playback
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, 'incomplete probe|Changed'):
                cli.run(self.out, runtime=True)
            self.assertTrue((self.out / 'profiles.json').exists())
            self.assertFalse((self.out / 'runtime.json').exists())


if __name__ == '__main__':
    unittest.main()
