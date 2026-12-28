"""Recheck real file hashes and synthetic PE images without invoking MSVC or Windows."""
from hashlib import sha256
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from studio_pe_test import image
import studio_msvc_recheck as cli
from size_tools import studio_msvc_compare as comparison, studio_msvc_recheck as review
from size_tools.studio_msvc_files import digest, save, write
from size_tools.studio_msvc_source import MEMBERS, PROFILES


class RecheckTests(unittest.TestCase):
    def setUp(self):
        root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.folder, self.out = root / 'build/original', root / 'build/new'
        self.enterContext(patch.object(cli, 'os', SimpleNamespace(name='nt')))
        self.enterContext(patch.object(cli, 'ROOT', root))
        self.enterContext(patch.object(cli.studio_maps, 'preflight', return_value='link.exe'))
        self.enterContext(patch('builtins.print'))
        self.fixtures = self.enterContext(patch.object(cli, 'fixtures'))
        self.play = self.enterContext(patch.object(cli, 'playback'))
        self.costs = self.enterContext(patch.object(cli, 'collect'))
        pe = dict(direct_imports=['user32.dll'], sections=[dict(name='.text', file_bytes=512)],
                  other_file_bytes=1024)
        self.enterContext(patch.object(comparison.windows, 'inspect', return_value=pe))
        self.rows, images = {}, {}
        identity = save(self.folder / 'inputs.json', dict(files={}))
        names = comparison.targets(True)[1]
        for index, profile in enumerate(PROFILES):
            build = dict(profile=profile, configure_only=False, source_sha256=identity, cache='local', jobs=1,
                         mcpp='v1', triple='x86_64-pc-windows-msvc', directory=str(index),
                         commands_sha256=profile, graph_sha256=profile, programs={}, ninja_log_sha256='log')
            row = self.rows[profile] = dict.fromkeys(comparison.SAME, 'same')
            row.update(build=build, links_sha256=dict.fromkeys(names, 'links'))
            for name, owner in names.items():
                path = self.folder / 'source/target/x86_64-windows-msvc' / str(index) / 'bin' / owner
                raw = image(index + 1)
                write(path / (name + '.exe'), raw)
                build['programs'][name] = sha256(raw).hexdigest()
            save(self.folder / profile / 'receipt.json', build)
            save(self.folder / profile / 'verified.json', row)
            images[profile] = comparison.stage(self.folder, profile, row, 'link.exe')
        self.programs = comparison.compare(self.rows, images)
        self.report = self.folder / 'profiles.json'
        self.pin = save(self.report, dict(members=MEMBERS, runs=self.rows, configure_only=False,
                                         release_accepted=False, schema='cgpui.studio.msvc-profiles.v1',
                                         package=comparison.PACKAGE, programs=self.programs))
        self.inspect = self.enterContext(patch.object(review, 'inspect', side_effect=self.check))

    def check(self, folder, identity, profile, receipt, linker, *, configure):
        self.assertEqual((folder, identity, configure), (self.folder, digest(self.folder / 'inputs.json'), False))
        self.assertEqual(receipt, self.rows[profile]['build'])
        return self.rows[profile]

    def run_trial(self, **kwargs):
        cli.run(Path('original'), Path(self.out.name), self.pin, **kwargs)

    def test_default_rechecks_and_restages_only(self):
        (self.folder / 'windows/dx12').mkdir()
        self.run_trial()
        self.assertEqual(self.inspect.call_count, 4)
        self.assertEqual(len(list(self.out.glob('windows/*/*.exe'))), 56)
        self.assertFalse((self.out / 'windows/dx12').exists())
        report = json.loads((self.out / 'recheck.json').read_bytes())
        self.assertEqual(report['profiles_sha256'], self.pin)
        self.assertFalse(report['release_accepted'])
        self.assertFalse((self.out / 'runtime.json').exists())
        self.play.assert_not_called()
        self.fixtures.assert_not_called()
        self.costs.assert_not_called()

    def test_playback_uses_fresh_directory_and_pinned_original(self):
        self.run_trial(runtime=True, timing='quick')
        self.play.assert_called_once_with(self.out, self.programs, self.report, self.pin, 'quick')
        self.assertEqual(digest(self.report), self.pin)
        self.assertFalse((self.folder / 'runtime.json').exists())

    def test_diagnostic_replay_keeps_original_build_directory(self):
        self.costs.side_effect = lambda *a, **kw: kw['diagnostics'].mkdir()
        self.run_trial(link_costs=True, text_ranges=True)
        self.costs.assert_called_once_with(self.folder, self.rows, 'link.exe', self.programs, self.pin,
                                           text_ranges=True, diagnostics=self.out)
        self.play.assert_not_called()

    def test_no_execution_or_output_on_changed_or_partial_evidence(self):
        for name in ('profiles.json', 'release/verified.json', 'windows/ship-size/lab_studio.exe',
                     'inputs.json', 'windows/ship-lto/extra.dll'):
            path = self.folder / name
            original = path.read_bytes() if path.is_file() else None
            path.write_bytes(b'changed')
            with self.subTest(name=name), self.assertRaises(ValueError):
                self.run_trial(runtime=True)
            if original is not None:
                path.write_bytes(original)
            self.assertFalse(self.out.exists())
        self.play.assert_not_called()
        self.costs.assert_not_called()

    def test_different_recomputed_objects_and_wrong_pins_fail_closed(self):
        real = self.pin
        for pin in ('', '0' * 64, real[:16]):
            self.pin = pin
            with self.assertRaises(ValueError):
                self.run_trial(link_costs=True)
        self.inspect.assert_not_called()
        self.pin = real
        self.rows['ship-lto']['objects_sha256'] = 'drift'
        with self.assertRaises(ValueError):
            self.run_trial(link_costs=True)
        self.costs.assert_not_called()

    def test_refuse_reused_destination_or_incompatible_options(self):
        for opts in (dict(timing='quick'), dict(text_ranges=True)):
            with self.assertRaises(ValueError):
                self.run_trial(**opts)
        self.out.mkdir()
        with self.assertRaises(FileExistsError):
            self.run_trial(runtime=True)
        self.play.assert_not_called()
        self.inspect.assert_not_called()

    def test_no_sibling_escape_or_trial_reuse(self):
        for trial, out in (('../build/original', 'new'), ('original', '../new'), ('original', 'original')):
            with self.assertRaises((ValueError, FileExistsError)):
                cli.run(Path(trial), Path(out), self.pin, runtime=True)
        self.inspect.assert_not_called()
        self.play.assert_not_called()

    def test_original_drift_after_reinspection_prevents_launch(self):
        for path in (self.report, self.folder / 'windows/ship-gw/lab_pdf.exe'):
            self.out = self.out.with_name('new-' + path.stem)
            raw = path.read_bytes()

            def drift(*args, **kwargs):
                kwargs['diagnostics'].mkdir()
                path.write_bytes(b'changed')

            self.costs.side_effect = drift
            with self.subTest(path=path), self.assertRaises(ValueError):
                self.run_trial(link_costs=True, runtime=True)
            self.play.assert_not_called()
            self.assertFalse((self.out / 'recheck.json').exists())
            path.write_bytes(raw)


if __name__ == '__main__':
    unittest.main()
