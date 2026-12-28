"""Isolated MSVC profiles must vary only the intended C/C++ switches."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import studio_msvc_inputs as inputs
from size_tools.studio_links import Link

OPTIONS = {'release': ['/O2'], 'ship-size': ['/O1'], 'ship-gw': ['/Gw', '/O2'],
           'ship-lto': ['/O2', '/GL'], 'ship-lines': ['/O2', '/Z7']}


class CompileTests(unittest.TestCase):
    def setUp(self):
        self.base = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.linker = self.base / 'link.exe'
        self.linker.write_bytes(b'link')
        self.linker.with_name('cl.exe').write_bytes(b'cl')

    def trial(self, profile='release', suffix='one', package='ba5eba11', owner='cgpui_ui', stem='widget'):
        root = self.base / suffix / 'source'
        target = root / 'target/x86_64-windows-msvc' / profile
        files = [(f'src/ui/{stem}.cpp', f'obj/{owner}/{package}/__ws/src/ui/{stem}.obj'),
                 ('third_party/plutovg/source/a.c', f'obj/vendor_plutovg/{package}/source/a.obj')]
        rows = []
        (root / 'include').mkdir(parents=True, exist_ok=True)
        for source, name in files:
            obj = target / name
            src = root / source
            for path in (src, obj):
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(path.name.encode())
            args = [str(self.linker.with_name('cl.exe')), '-I' + str(root / 'include'), '/MT', '/DNDEBUG']
            if source.endswith('.cpp'):
                args += ['/std:c++latest', '/ifcSearchDir', str(target / 'ifc.cache')]
            args += [*OPTIONS[profile], '-c', str(src), '-o', str(obj)]
            rows.append(dict(arguments=args, directory=str(target), file=str(src), output=str(obj)))
        edges = dict(app=Link([name for _, name in files], [], {}), shared=Link([files[1][1]], [], {}))
        return dict(target=target, edges=edges, database=rows, linker=self.linker, source_root=root, profile=profile)

    def test_only_expected_switches_and_locations_vary(self):
        expected = inputs.common_commands(**self.trial())
        self.assertRegex(expected, '^[a-f0-9]{64}$')
        for profile in OPTIONS:
            trial = self.trial(profile, profile, 'deadc0de')
            trial['database'].reverse()
            with self.subTest(profile=profile):
                rows = inputs.inspect_inputs(**trial)
                self.assertEqual([row['language'] for row in rows.values()], ['c++', 'c'])
                self.assertEqual(inputs.common_commands(**trial), expected)

    def test_both_languages_must_use_exactly_the_requested_profile(self):
        for profile in OPTIONS:
            for language in range(2):
                for wrong in (*[p for p in OPTIONS if p != profile], 'unknown'):
                    trial = self.trial(profile)
                    row = trial['database'][language]
                    # The other language keeps its correct settings.
                    row['arguments'][-4-len(OPTIONS[profile]):-4] = OPTIONS.get(wrong, ['/Oz'])
                    with self.subTest(profile=profile, language=language, wrong=wrong):
                        self.reject(trial)

    def reject(self, trial):
        for operation in (inputs.inspect_inputs, inputs.common_commands):
            with self.assertRaises(ValueError):
                operation(**trial)

    def test_reject_duplicate_and_overriding_switches(self):
        for profile, flags in OPTIONS.items():
            trial = self.trial(profile)
            for flag in (*flags, '/MT', '/DNDEBUG', '/GL-', '/Gy-', '/Gw-', '/Ob0', '/Zi', '@other.rsp', '/link'):
                for row in trial['database']:
                    row['arguments'].insert(1, flag)
                    with self.subTest(profile=profile, flag=flag, file=row['file']):
                        self.reject(trial)
                    row['arguments'].pop(1)

    def test_signature_binds_owners_sources_and_remaining_arguments_in_order(self):
        baseline = inputs.common_commands(**self.trial())
        self.assertNotEqual(inputs.common_commands(**self.trial(owner='cgpui_other')), baseline)
        self.assertNotEqual(inputs.common_commands(**self.trial(stem='draw')), baseline)
        for language in range(2):
            trial = self.trial()
            args = trial['database'][language]['arguments']
            args[2], args[3] = args[3], args[2]
            self.assertNotEqual(inputs.common_commands(**trial), baseline)
            args[2], args[3] = args[3], args[2]
            args.insert(1, '/Gy')
            self.assertNotEqual(inputs.common_commands(**trial), baseline)
            args.pop(1)
            args[1] = '-I' + str(trial['source_root'] / 'src')
            self.assertNotEqual(inputs.common_commands(**trial), baseline)

    def test_unknown_profile_wrong_root_or_cross_copy_include(self):
        trial = self.trial()
        sibling = self.trial(suffix='two')
        self.reject(dict(trial, profile='ship-other'))
        self.reject(dict(trial, source_root=sibling['source_root']))
        trial['database'][0]['arguments'][1] = '-I' + str(sibling['source_root'] / 'include')
        self.reject(trial)

    def test_ifc_search_directory_cannot_refer_to_another_profile(self):
        trial = self.trial()
        args = trial['database'][0]['arguments']
        other = self.trial('ship-size')
        args[args.index('/ifcSearchDir') + 1] = str(other['target'] / 'ifc.cache')
        self.reject(trial)

    def test_preflight_does_not_count_as_build_evidence(self):
        trial = self.trial('ship-gw')
        expected = inputs.common_commands(**trial)
        Path(trial['database'][1]['output']).unlink()
        self.assertEqual(inputs.common_commands(**trial), expected)
        with self.assertRaises(ValueError):
            inputs.inspect_inputs(**trial)

    def test_object_ids_are_the_only_removable_path_component(self):
        for package in ('123', 'otherdir', '01234abcde', '01234567/nested'):
            with self.subTest(package=package):
                self.reject(self.trial(package=package))
        trial = self.trial()
        obj = trial['edges']['shared'].objects[0]
        trial['edges']['shared'].objects.append(obj.replace('ba5eba11', 'cafe0123'))
        self.reject(trial)

    def test_all_commands_checks_non_linked_entries_and_rejects_unknown_languages(self):
        for profile in OPTIONS:
            trial = self.trial(profile)
            expected = inputs.common_commands(**trial)
            # The C file exists in the database but not this consumer's link.
            trial['edges'] = dict(app=Link(trial['edges']['app'].objects[:1], [], {}))
            selected = inputs.common_commands(**trial)
            all_args = {key: value for key, value in trial.items() if key != 'edges'}
            self.assertEqual(inputs.all_commands(**all_args), expected)
            self.assertNotEqual(selected, expected)
            c = trial['database'][1]
            c['arguments'].insert(1, '/Od')
            self.assertEqual(inputs.common_commands(**trial), selected)
            with self.assertRaises(ValueError):
                inputs.all_commands(**all_args)
            c['arguments'].pop(1)
            asm = Path(c['file']).with_suffix('.asm')
            asm.write_bytes(b'not C')
            c['file'] = c['arguments'][-3] = str(asm)
            for rows in ([], [None], [{}], trial['database']):
                with self.assertRaises(ValueError):
                    inputs.all_commands(**dict(all_args, database=rows))


if __name__ == '__main__':
    unittest.main()
