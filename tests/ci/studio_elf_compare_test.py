"""Three-way checks for path-normalized Release versus two separately built candidates."""
from copy import deepcopy
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
import studio_linux
from size_tools.studio_elf_compare import compare, PROFILES, SAME
from size_tools.studio_elf_link import link, stage


def fixture(name, profile):
    base = profile == 'release'
    build = dict.fromkeys(SAME, 'fixed')
    build.update(profile=profile, commands=name, programs={'lab_studio': 'direct' if base else 'gc'},
                 app_objects_sha256=profile, compilation=dict(common_sha256='cpp', unique_inputs=10))
    variants = {}
    for variant, size in (('direct', 1000), ('gc', 450)):
        row = dict(sha256=variant, bytes=size, build_id=variant, dynamic=[['NEEDED', 'libc.so.6']])
        if not base:
            row.update(bytes=size + 800, bundle=dict(runtime_bytes=size - 50, symbols_bytes=850,
                       runtime=dict(zip_bytes=150), symbols=dict(zip_bytes=600),
                       external_bytes=100, document_bytes=10, with_provider_bytes=size + 50, with_fixture_bytes=size + 60))
        variants[variant] = row
    maps = {k: dict(attribution_sha256=k, text_bytes=2, fill_bytes=1) for k in ('before', 'after')}
    case = dict(device=dict(adapter='software'), first_frames=4, injected_scenario=True)
    runtime = dict(initial_libraries={'libc.so.6': '/lib64/libc.so.6'}, cases={'x11': case})
    if not base:
        runtime['stack'] = [dict(frame=0, line=6)]
    return dict(build=build, variants=variants, matched='direct' if base else 'gc', maps=maps,
                driver_sha256=profile, runtime=runtime)


class ComparisonTests(unittest.TestCase):
    def setUp(self):
        self.runs = {name: fixture(name, profile) for name, profile in PROFILES.items()}

    def test_separate_costs_not_added_savings(self):
        report = compare(self.runs, ('x11',))
        self.assertEqual(report['release_gc_saving'], 550)
        self.assertEqual(report['runtime_saving'], 600)
        self.assertEqual(report['runtime_percent_saved'], 60)
        self.assertEqual(report['first_frame_launches'], 12)
        self.assertEqual(report['injected_scenarios'], 3)
        self.assertEqual(report['with_provider_bytes'], 500)

    def test_mixed_or_incomplete_evidence_is_not_a_repeat(self):
        changes = ['baseline.build.' + key for key in SAME]
        changes += ['baseline.build.compilation.common_sha256', 'baseline.variants.gc.dynamic',
                    'baseline.matched', 'repeat.build.app_objects_sha256', 'repeat.variants.direct.sha256',
                    'repeat.maps.after.attribution_sha256', 'repeat.maps.before.fill_bytes',
                    'repeat.variants.gc.bundle.symbols.zip_bytes', 'repeat.driver_sha256',
                    'repeat.runtime.initial_libraries', 'repeat.runtime.stack',
                    'baseline.runtime.cases.x11.first_frames', 'baseline.runtime.cases.x11.device']
        for field in changes:
            trial = deepcopy(self.runs)
            *parts, last = field.split('.')
            item = trial
            for part in parts:
                item = item[part]
            item[last] = 'changed'
            with self.subTest(field=field), self.assertRaises(ValueError):
                compare(trial, ('x11',))
        with self.assertRaises(ValueError):
            compare(self.runs, ('x11', 'wayland'))
        self.runs['repeat'] = self.runs['first']
        with self.assertRaises(ValueError):
            compare(self.runs, ('x11',))

    def test_stage_rejects_profile_or_relink_mismatch_before_packaging(self):
        with TemporaryDirectory() as folder, patch('size_tools.studio_elf_link.verified') as verified, \
                patch('size_tools.studio_elf_link.describe', return_value={'dynamic': []}), \
                patch('size_tools.studio_elf_link.check_environment'):
            root = Path(folder)
            binary = root / 'lab_studio'
            binary.write_bytes(b'original')
            verified.return_value = ({}, {'lab_studio': binary}, root, [], [])
            with self.assertRaisesRegex(ValueError, 'recycling'):
                stage(root, root / 'wrong', 'ship-linux', None, None)
            with patch('size_tools.studio_elf_link.link') as relink:
                def create(path, *args):
                    path.mkdir()
                    (path / 'lab_studio').write_bytes(b'other')
                    return {'dynamic': []}
                relink.side_effect = create
                with self.assertRaisesRegex(ValueError, 'map replay'):
                    stage(root, root / 'release', 'release', None, None)

    def test_prepare_only_never_builds_or_launches(self):
        with TemporaryDirectory() as folder, patch.object(studio_linux, 'prepare') as prepare, \
                patch.object(studio_linux, 'check_environment'), patch.object(studio_linux, 'compile_clean') as build:
            dest = Path(folder).resolve() / 'fresh'
            self.assertEqual(studio_linux.run(dest, 2, (), True), dest / 'source/mcpp.toml')
            prepare.assert_called_once_with(dest)
            build.assert_not_called()

    def test_link_preserves_order_and_only_toggles_gc(self):
        with TemporaryDirectory() as folder, patch('size_tools.studio_elf_link.describe', return_value={}), \
                patch('size_tools.studio_elf_link.subprocess.check_output', return_value=b'150 200') as measure:
            for mode in (False, True):
                root = Path(folder) / str(mode)
                flags = ['-specs=x', '-Wl,--gc-sections', '-lz', '-lm', '-lz']
                row = link(root, root.parent, ['one.o', 'two.o'], flags, mode)
                command = measure.call_args.args[0]
                expected = flags if mode else [flags[0], *flags[2:]]
                self.assertEqual(command[4:], ['one.o', 'two.o', '-o', root / 'lab_studio', *expected,
                                                '-Xlinker', '-Map', '-Xlinker', root / 'studio.map'])
                self.assertEqual(row, dict(gc=mode, link_ns=150, largest_child_peak_kib=200))

    def test_build_sequence_stops_on_source_drift(self):
        with TemporaryDirectory() as folder, patch.object(studio_linux, 'prepare') as prepare, \
                patch.object(studio_linux, 'fixture_files', return_value=dict.fromkeys(studio_linux.PDF, 'test')), \
                patch.object(studio_linux, 'check_environment'), patch.object(studio_linux, 'resources'), \
                patch.object(studio_linux, 'compile_clean') as build, patch.object(studio_linux, 'evaluate') as evaluate:
            root = Path(folder).resolve()
            prepare.side_effect = ['a', 'b', 'a']
            with self.assertRaisesRegex(ValueError, 'Changed workspace'):
                studio_linux.run(root / 'drift', 2, ('x11',), False)
            build.assert_not_called()
            evaluate.assert_not_called()
            dest = root / 'clean'
            prepare.side_effect = ['a'] * 3
            result = studio_linux.run(dest, 2, ('x11',), False)
            self.assertEqual(result, dest / 'evidence/report.json')
            self.assertEqual([cmd.args for cmd in build.call_args_list],
                             [(dest / name, profile, 2) for name, profile in PROFILES.items()])
            evaluate.assert_called_once_with(dest, dest / 'evidence', ('x11',), Path('test'), Path('test'))
