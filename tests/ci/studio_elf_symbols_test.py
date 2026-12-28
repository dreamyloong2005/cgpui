"""Synthetic ELF64 fixtures. No native binutils required on CI."""
from pathlib import Path
from struct import pack, pack_into
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from zlib import crc32

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import svg_elf_symbols as elf


FILENAME = 'lab_svg_window.debug'


def image(*, identity=b'ID42', code=b'probe', link=None, symbols=True):
    note = pack('<III', 4, len(identity), 3) + b'GNU\0' + identity
    records = [(b'.note.gnu.build-id', 7, note), (b'.text', 1, code)]
    if symbols:
        records.extend([(b'.debug_line', 1, b'lines'), (b'.symtab', 2, b'symbols')])
    if link is not None:
        records.append((b'.gnu_debuglink', 1, link))
    names = b'\0.shstrtab\0' + b''.join(name + b'\0' for name, _, _ in records)
    records.insert(0, (b'.shstrtab', 3, names))
    count = 1 + len(records)
    data = bytearray(64 * (count + 1))
    data[:7] = b'\x7fELF\x02\x01\x01'
    pack_into('<Q', data, 40, 64)
    pack_into('<HHH', data, 58, 64, count, 1)
    for index, (name, kind, payload) in enumerate(records, 2):
        pack_into('<II', data, 64 * index, names.index(name), kind)
        pack_into('<QQ', data, 64 * index + 24, len(data), len(payload))
        data.extend(payload)
    return bytes(data)


def debuglink(debug):
    return FILENAME.encode() + b'\0\0\0\0' + pack('<I', crc32(debug))


class ElfSymbolTests(unittest.TestCase):
    def test_verify_triplet_and_restore_entry_without_local_path(self):
        debug = image(code=b'')
        stripped = image(symbols=False, link=debuglink(debug))
        self.assertEqual(elf.verify(image(), stripped, debug, FILENAME), ('49443432', crc32(debug)))
        for program, source in [('lab_bitmap_window', 'bitmap.cpp'), ('lab_svg_window', 'vector.cpp')]:
            output = [b'000123 T main\n', f'/a/local/{source}:4\n'.encode()]
            with patch.object(elf, 'tool', side_effect=output) as tool:
                entry = elf.source_line(Path(program), Path(FILENAME))
            self.assertEqual(entry, ('0x000123', source, 4))
            self.assertEqual(tool.call_args.args, ('addr2line', '-e', Path(FILENAME), '0x000123'))

    def test_stale_or_wrong_filename_padding_crc_and_code_are_rejected(self):
        debug = image(code=b'')
        link = debuglink(debug)
        wrong = [link[:-1], link + b'\0', b'wrong' + link[5:], link[:-5] + b'!' + link[-4:],
                 link[:-4] + pack('<I', crc32(debug) ^ 1), None]
        for damaged in wrong:
            with self.subTest(link=damaged), self.assertRaisesRegex(ValueError, 'debuglink'):
                elf.verify(image(), image(symbols=False, link=damaged), debug, FILENAME)
        with self.assertRaisesRegex(ValueError, 'code'):
            elf.verify(image(), image(code=b'wrong', symbols=False, link=link), debug, FILENAME)
        with self.assertRaisesRegex(ValueError, 'separate symbols'):
            elf.verify(image(), image(link=link), debug, FILENAME)

    def test_all_three_build_ids_required(self):
        for index in range(3):
            files = [image(), image(symbols=False), image()]
            files[index] = image(identity=b'else')
            with self.assertRaisesRegex(ValueError, 'Mismatched GNU build ID'):
                elf.verify(*files, FILENAME)
        for data in (image(identity=b''), image().replace(b'GNU\0', b'BAD\0')):
            with self.assertRaisesRegex(ValueError, 'build ID'):
                elf.build_id(elf.sections(data))

    def test_reject_non_elf_corrupt_bounds_and_ambiguous_tables(self):
        data = image()
        for damaged in [data[:63], data[:-1], data.replace(b'\x7fELF', b'\x7fELG'),
                        data[:5] + b'\x02' + data[6:], data[:4] + b'\x01' + data[5:]]:
            with self.assertRaises(ValueError):
                elf.sections(damaged)
        for offset, value in [(40, len(data)), (128, 999), (132, 1), (256, 11)]:
            bad = bytearray(data)
            pack_into('<I', bad, offset, value)
            with self.assertRaises(ValueError):
                elf.sections(bytes(bad))

    def test_missing_or_ambiguous_symbol_and_wrong_sources_rejected(self):
        for nm, source in [(b'', b''), (b'012 t main', b''), (b'012 T main\n012 T main', b''),
                           (b'012 T main', b'??:0'), (b'012 T main', b'vector.cpp:0'),
                           (b'012 T main', b'bitmap.cpp:4')]:
            with patch.object(elf, 'tool', side_effect=[nm, source]), self.assertRaises(ValueError):
                elf.source_line(Path('lab_svg_window'), Path(FILENAME))

    def test_refuse_existing_symbols_and_mcpp_build_tree(self):
        with TemporaryDirectory() as tmp, patch.object(elf, 'tool') as tool:
            root = Path(tmp).resolve()
            symbols = root / 'symbols'
            symbols.mkdir()
            program = root / 'lab_svg_window'
            program.write_bytes(image())
            (symbols / FILENAME).write_bytes(b'keep')
            with self.assertRaises(FileExistsError):
                elf.split(program, symbols)
            (root / 'build.ninja').touch()
            with self.assertRaises(ValueError):
                elf.split(program, symbols)
            tool.assert_not_called()
            self.assertEqual((symbols / FILENAME).read_bytes(), b'keep')
            self.assertEqual(program.read_bytes(), image())


if __name__ == '__main__':
    unittest.main()
