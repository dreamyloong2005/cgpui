"""Isolated Windows builds must remain comparable across all four optimization choices."""
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from zipfile import ZipFile

from studio_pe_test import image
from size_tools import studio_msvc_compare as trial
from size_tools.studio_msvc_matrix import check_files


class ComparisonTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()
        self.programs = trial.targets(True)[1]
        self.runs = {}
        self.images = {}
        self.enterContext(patch.object(trial.windows, 'inspect', return_value=self.pe(len(image(1)))))
        for index, profile in enumerate(trial.PROFILES):
            build = dict(profile=profile, source_sha256='source', cache='local', jobs=1, configure_only=False,
                         directory=str(index), commands_sha256=f'commands{index}', graph_sha256=f'graph{index}',
                         triple='x86_64-pc-windows-msvc', mcpp='2026.12.13.2', programs={})
            self.runs[profile] = {k: 'same' for k in trial.SAME}
            self.runs[profile].update(build=build, links_sha256={name: name for name in self.programs})
            self.images[profile] = {}
            for name in self.programs:
                size = [2000, 1500, 2000, 2345][index]
                stamp = sha256((profile + name).encode()).hexdigest()
                build['programs'][name] = stamp
                self.images[profile][name] = dict(exe_sha256=stamp, exe_bytes=size, exe_zip_bytes=size // 2,
                                                  normalized_pe_sha256=stamp, normalized_zip_bytes=size // 2 + index,
                                                  pe=self.pe(size))

    @staticmethod
    def pe(size):
        return dict(direct_imports=['user32.dll'], sections=[dict(name='.text', file_bytes=size - 300)],
                    other_file_bytes=300)

    def test_each_difference_is_relative_to_release_and_can_be_negative(self):
        programs = trial.compare(self.runs, self.images)
        self.assertEqual(programs.keys(), self.programs.keys())
        for rows in programs.values():
            self.assertEqual(list(rows), list(trial.PROFILES))
            self.assertEqual([r['exe_saved_bytes'] for r in rows.values()], [0, 500, 0, -345])
            self.assertEqual([r['zip_saved_bytes'] for r in rows.values()], [0, 250, 0, -172])
            self.assertEqual([r['normalized_zip_saved_bytes'] for r in rows.values()], [0, 249, -2, -175])
            self.assertEqual(rows['ship-size']['section_saved_bytes'], {'.text': 500})
            self.assertEqual(rows['ship-lto']['section_saved_bytes'], {'.text': -345})

    def test_preserve_raw_zip_but_ignore_linker_stamp_for_control(self):
        name = 'same.exe'
        raw = image(123456)
        before, after = trial.archives(name, raw), trial.archives(name, image(789))
        self.assertNotEqual(before['exe_sha256'], after['exe_sha256'])
        self.assertEqual(before['normalized_pe_sha256'], after['normalized_pe_sha256'])
        self.assertEqual(before['normalized_zip_bytes'], after['normalized_zip_bytes'])
        for source, key in [(raw, 'exe_zip_bytes'), (image(0), 'normalized_zip_bytes')]:
            path = self.root / (key + '.zip')
            trial.single_executable(path, name, source)
            self.assertEqual(before[key], path.stat().st_size)
            with ZipFile(path) as package:
                self.assertEqual(package.read(name), source)

    def test_sections_including_headers_must_account_for_entire_image(self):
        pe = self.images['ship-size']['lab_dock']['pe']
        pe.update(other_file_bytes=350, sections=[dict(name='.text', file_bytes=1100),
                                                  dict(name='.reloc', file_bytes=50)])
        row = trial.compare(self.runs, self.images)['lab_dock']['ship-size']
        self.assertEqual(row['section_saved_bytes'], {'.text': 600, '.reloc': -50})
        self.assertEqual(row['other_saved_bytes'], -50)
        pe['other_file_bytes'] += 1
        with self.assertRaisesRegex(ValueError, 'section file bytes'):
            trial.compare(self.runs, self.images)

    def test_incomplete_or_reused_build_is_not_a_comparison(self):
        for key in (*trial.SAME, 'mcpp', 'triple', 'profile', 'source_sha256', 'cache', 'jobs',
                    'directory', 'commands_sha256', 'graph_sha256', 'configure_only'):
            runs = deepcopy(self.runs)
            candidate = runs['ship-lto']
            if key == 'links_sha256':
                candidate[key]['lab_studio'] = 'different order'
            elif key in trial.SAME:
                candidate[key] = 'other'
            elif key in ('directory', 'commands_sha256', 'graph_sha256'):
                candidate['build'][key] = runs['release']['build'][key]
            else:
                candidate['build'][key] = 'other'
            with self.subTest(key=key), self.assertRaises(ValueError):
                trial.compare(runs, self.images)
        del self.runs['ship-gw']
        with self.assertRaises(ValueError):
            trial.compare(self.runs, self.images)

    def test_configuration_has_ten_examples_and_no_images(self):
        for row in self.runs.values():
            row['build']['configure_only'] = True
            row['links_sha256'] = {name: name for name in trial.NAMES[1:]}
        trial.paired(self.runs, configure=True)
        with self.assertRaises(ValueError):
            trial.compare(self.runs, self.images)
        with self.assertRaises(ValueError):
            trial.stage(self.root, 'release', self.runs['release'], None)
        self.assertFalse((self.root / 'windows').exists())

    def test_missing_changed_or_unmatched_image(self):
        bad = self.images['ship-size']['lab_pdf']
        bad['pe']['direct_imports'].append('extra.dll')
        with self.assertRaises(ValueError):
            trial.compare(self.runs, self.images)
        bad['pe']['direct_imports'].pop()
        bad['exe_sha256'] = 'different'
        with self.assertRaises(ValueError):
            trial.compare(self.runs, self.images)
        del self.images['ship-size']['lab_pdf']
        with self.assertRaises(ValueError):
            trial.compare(self.runs, self.images)

    def test_only_original_executables_reach_runtime(self):
        staged = {}
        for index, profile in enumerate(trial.PROFILES):
            build = self.runs[profile]['build']
            for name, owner in self.programs.items():
                path = self.root / 'source/target/x86_64-windows-msvc' / str(index) / 'bin' / owner
                data = image(index + 1)
                trial.write(path / (name + '.exe'), data)
                (path / 'other.dll').write_bytes(b'not staged')
                build['programs'][name] = sha256(data).hexdigest()
            staged[profile] = trial.stage(self.root, profile, self.runs[profile], 'link.exe')
            for item in staged[profile].values():
                self.assertEqual(item['exe_bytes'], len(data))
                self.assertGreater(item['exe_zip_bytes'], 0)
        programs = trial.compare(self.runs, staged)
        windows = self.root / 'windows'
        check_files(windows, programs, modes=trial.PROFILES)
        (windows / 'ship-lto/lab_studio.exe').write_bytes(image(999))
        with self.assertRaisesRegex(ValueError, 'Changed staged image'):
            check_files(windows, programs, modes=trial.PROFILES)


if __name__ == '__main__':
    unittest.main()
