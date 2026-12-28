"""Offline source-line checks for MSVC entry RVAs, never a live crash-stack test."""
from hashlib import sha256
from pathlib import Path
from struct import pack_into
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from studio_msvc_symbols_test import BASE, DOCK, MAP, PANELS, SAMPLES, process
from studio_pdb_test import AGE, GUID, image, pdb
from size_tools import studio_msvc_lines as lines, studio_msvc_symbols as symbols
from size_tools.svg_targets import targets


ROOT = Path(__file__).resolve().parents[2]
DOCK_FILE = 'src/dock/paint.cpp'
PANEL_FILE = 'examples/studio/paint.cpp'
MAIN = 'examples/studio/main.cpp'


def binary(name, age=AGE):
    data = bytearray(image(name, age=age))
    pack_into('<Q', data, 88 + 24, BASE)
    pack_into('<I', data, 88 + 56, 12288)
    return bytes(data)


class LineTests(unittest.TestCase):
    def setUp(self):
        self.folder = Path(self.enterContext(TemporaryDirectory(prefix='PDB space '))).resolve()
        self.source = self.folder / 'source'
        self.source.mkdir()
        self.exe = self.folder / 'lab_studio.exe'
        self.pdb = self.exe.with_suffix('.pdb')
        self.pdb.write_bytes(pdb())
        self.missing = process(1, err=b'lab_studio.pdb: No such file or directory')
        self.run = self.enterContext(patch.object(symbols.subprocess, 'run'))
        self.files = (MAIN, DOCK_FILE, PANEL_FILE)
        for name, signature in zip(self.files, ('int main()', 'void DockHost::paint()', 'void Panels::paint()')):
            path = self.source / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('// before\n' + signature + ' {\n  work();\n}\nvoid other() {}\n', 'utf8')

    def answer(self, source, names, numbers):
        return ''.join(f'{s}\r\n{source / path}:{n}:0\r\n\r\n'
                       for s, path, n in zip(SAMPLES.values(), names, numbers)).encode()

    def resolve(self):
        return lines.lookup('symbolizer', self.exe, binary(self.pdb.name), MAP, self.pdb, self.source)

    def test_lookup_uses_original_map_rvas_and_exact_pdb(self):
        data = self.answer(self.source, self.files, (2, 2, 3))
        data = data.replace(str(self.source / DOCK_FILE).encode(),
                            str(self.source / 'packages/dock/../../src/dock/paint.cpp').encode())
        self.run.side_effect = [self.missing, process(0, data)]
        result = self.resolve()
        self.assertEqual(result['public_rvas'], SAMPLES)
        self.assertTrue(result['source_lines'] and result['missing_rejected'])
        self.assertEqual((result['guid'], result['age']), (str(GUID), AGE))
        for call in self.run.call_args_list:
            args, = call.args
            self.assertEqual(args[-3:], list(SAMPLES))
            self.assertTrue({'--relative-address', '--no-demangle', '--no-inlines'} <= set(args))
            self.assertNotEqual(call.kwargs['cwd'], self.folder)
        for rva, path, n in zip(SAMPLES, self.files, (2, 2, 3)):
            self.assertEqual(result['locations'][rva], dict(function=SAMPLES[rva], source=path, line=n,
                             column=0, source_sha256=sha256((self.source / path).read_bytes()).hexdigest()))

    def test_each_desktop_target_maps_to_its_actual_entry_and_only_studio_has_paint(self):
        probes = {'lab_bitmap_window': 'tests/performance/svg_windows/bitmap.cpp',
                  'lab_svg_window': 'tests/performance/svg_windows/vector.cpp',
                  'lab_empty': 'examples/component_lab/empty.cpp', 'lab_studio_probe': 'tests/studio/native.cpp'}
        outputs = targets(True)[1]
        self.assertEqual(len(outputs), 14)
        for name in outputs:
            exe = self.folder / (name + '.exe')
            debug = exe.with_suffix('.pdb')
            if not debug.exists():
                debug.write_bytes(pdb())
            paths = [probes.get(name, f'examples/{name[4:]}/main.cpp')]
            if name in ('lab_studio', 'lab_studio_probe'):
                paths += [DOCK_FILE, PANEL_FILE]
            numbers = []
            for path, text in zip(paths, ('int main(', 'void DockHost::paint(', 'void Panels::paint(')):
                rows = (ROOT / path).read_text('utf8').splitlines()
                numbers.append(next(i for i, row in enumerate(rows, 1) if row.startswith(text)))
            self.run.side_effect = [process(1, err=debug.name.encode() + b': No such file or directory'),
                                    process(0, self.answer(ROOT, paths, numbers))]
            with self.subTest(name=name):
                result = lines.lookup('symbolizer', exe, binary(debug.name), MAP, debug, ROOT)
                self.assertEqual([r['source'] for r in result['locations'].values()], paths)

    def test_wrong_symbol_source_or_location_is_not_a_verified_line(self):
        valid = self.answer(self.source, self.files, (2, 2, 3))
        wrong = self.answer(self.folder / 'elsewhere', self.files, (2, 2, 3))
        swapped = self.answer(self.source, (MAIN, PANEL_FILE, DOCK_FILE), (2, 2, 3))
        for bad in (wrong, swapped, b'', valid + valid, valid.replace(DOCK.encode(), PANELS.encode()),
                    valid.replace(b'main\r\n', b'mainCRTStartup\r\n'),
                    valid.replace(b':2:0', b':0:0'), valid.replace(b':2:0', b':1:0'),
                    valid.replace(b':2:0', b':5:0'), valid.replace(b':2:0', b':2:-1'),
                    valid.replace(b':3:0', b':3000:0'), valid.replace(b':3:0', b':3:0\nextra')):
            self.run.side_effect = [self.missing, process(0, bad)]
            with self.assertRaises(ValueError):
                self.resolve()
        (self.source / DOCK_FILE).write_text('void DockHost::paintOther() {\n  work();\n}\n', 'utf8')
        self.run.side_effect = [self.missing, process(0, valid)]
        with self.assertRaises(ValueError):
            self.resolve()

    def test_wrong_identity_or_incomplete_negative_control(self):
        with self.assertRaisesRegex(ValueError, 'GUID/age'):
            lines.lookup('symbolizer', self.exe, binary(self.pdb.name, AGE + 1), MAP, self.pdb, self.source)
        self.run.assert_not_called()
        self.run.return_value = process(0, self.answer(self.source, self.files, (2, 2, 3)))
        with self.assertRaisesRegex(ValueError, 'unresolved'):
            self.resolve()
        self.run.assert_called_once()

    def test_windows_branch_and_normalized_absolute_path_are_required(self):
        exe = self.folder / 'lab_media.exe'
        debug = exe.with_suffix('.pdb')
        debug.write_bytes(pdb())
        path = ROOT / 'examples/media/main.cpp'
        numbers = [n for n, text in enumerate(path.read_text('utf8').splitlines(), 1) if text.startswith('int main(')]
        self.assertGreater(len(numbers), 1)

        def probe(file, number):
            self.run.side_effect = [process(1, err=debug.name.encode() + b': No such file or directory'),
                                    process(0, f'main\n{file}:{number}:0\n\n'.encode())]
            return lines.lookup('symbolizer', exe, binary(debug.name), MAP, debug, ROOT)

        self.assertTrue(probe(path.as_posix(), numbers[0])['source_lines'])
        for file in (path.name, path.relative_to(ROOT), ROOT / 'examples/charts/main.cpp'):
            with self.assertRaises(ValueError):
                probe(file, numbers[0])
        for number in numbers[1:]:
            with self.assertRaises(ValueError):
                probe(path, number)


if __name__ == '__main__':
    unittest.main()
