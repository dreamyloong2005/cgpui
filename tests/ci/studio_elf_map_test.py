"""GNU ld 2.47 map accounting fixtures; no compiler or linker required."""
from hashlib import sha256
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools.studio_elf_map import compare

BEFORE = """Discarded input sections
 .text          0x0000000000000000       0xf0 obj/test/unused.o
Linker script and memory map

.text           0x0000000000002000       0x30
 *(.text .stub .text.* .gnu.linkonce.t.*)
 .text          0x0000000000002000        0x8 obj/ui/aa/name.o
                0x0000000000002000                alpha()
                0x0000000000002000                alias()
 *fill*         0x0000000000002008        0x8
 .text.function.with.long.name
                0x0000000000002010        0x7 obj/render/aa/name.o
 .text          0x0000000000002017        0x1 obj/ui/aa/name.o
 .text          0x0000000000002018       0x10 lib/a.a(name.o)
 .text          0x0000000000002028        0x8 lib/b.a(name.o)
 .text          0x0000000000002030        0x0 /usr/lib/crtn.o

.fini           0x0000000000002030        0xd
 .fini          0x0000000000002030        0xd obj/test/unused.o
OUTPUT(/tmp/app elf64-x86-64)
"""

AFTER = """Linker script and memory map
.text 0x1800 0x10
 .text 0x1800 0x4 obj/ui/aa/name.o
 .text 0x1804 0x6 lib/a.a(name.o)
 .text 0x180a 0x6 lib/a.a(other.o)
OUTPUT(/tmp/app elf64-x86-64)
"""


class ElfMapTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.before = Path(temp.name) / 'before.map'
        self.after = Path(temp.name) / 'after.map'
        self.before.write_bytes(BEFORE.encode())
        self.after.write_bytes(AFTER.encode())

    def test_ranges_not_symbols_and_archive_members_not_basenames(self):
        result = compare(self.before, self.after, 48, 16)
        a, b = result['before'], result['after']
        self.assertEqual(a['map_sha256'], sha256(BEFORE.encode()).hexdigest())
        self.assertEqual((a['attributed_bytes'], a['unattributed_bytes'], a['fill_bytes']), (40, 8, 8))
        self.assertEqual((b['attributed_bytes'], b['unattributed_bytes'], b['fill_bytes']), (16, 0, 0))
        self.assertEqual((a['objects'], a['libraries'], b['objects'], b['libraries']), (4, 4, 3, 2))
        self.assertEqual(a['top_objects'], [
            dict(name='lib/a.a(name.o)', bytes=16), dict(name='obj/ui/aa/name.o', bytes=9),
            dict(name='lib/b.a(name.o)', bytes=8), dict(name='obj/render/aa/name.o', bytes=7)])
        self.assertEqual(b['top_libraries'], [dict(name='lib/a.a', bytes=12), dict(name='obj/ui', bytes=4)])
        self.assertEqual(result['text_saved_bytes'], 32)
        self.assertEqual(result['library_savings'][0], dict(name='lib/b.a', before_bytes=8,
                                                            after_bytes=0, saved_bytes=8))
        self.assertEqual(result['library_savings'][-1], dict(name='lib/a.a', before_bytes=16,
                                                             after_bytes=12, saved_bytes=4))
        self.assertEqual(result['object_savings'][0]['saved_bytes'], 10)
        self.assertEqual(compare(self.after, self.before, 16, 48)['text_saved_bytes'], -32)

    def test_deltas_before_top_twenty_and_stable_tie_order(self):
        def rows(n):
            values = [f' .text {hex(i * 2)} 0x2 obj/mod{19-i:02}/x.o' for i in range(20)]
            if n:
                values.append(' .text 0x28 0x1 obj/tiny/x.o')
            return '\n'.join(['Linker script and memory map', f'.text 0x0 {hex(40 + n)}', *values,
                              'OUTPUT(app elf64-x86-64)'])
        self.before.write_text(rows(1), 'utf8')
        self.after.write_text(rows(0), 'utf8')
        result = compare(self.before, self.after, 41, 40)
        self.assertEqual(result['before']['objects'], 21)
        self.assertEqual([x['name'] for x in result['before']['top_libraries']],
                         [f'obj/mod{i:02}' for i in range(20)])
        self.assertEqual(result['object_savings'], [dict(name='obj/tiny/x.o', before_bytes=1,
                                                        after_bytes=0, saved_bytes=1)])

    def test_missing_or_ambiguous_map_rejected(self):
        for bad in (BEFORE + BEFORE, BEFORE.replace('Linker script and memory map', 'missing'),
                    BEFORE.replace('OUTPUT', 'missing'), BEFORE.replace('elf64-x86-64', 'elf32-i386'),
                    BEFORE.replace('.fini ', '.text '), BEFORE.replace('0x30\n', '0x3z\n'),
                    BEFORE.replace('obj/render/aa/name.o', 'unknown'), BEFORE.replace(' *fill*', ' *stub*'),
                    BEFORE.replace(' .text.function.with.long.name', ''), BEFORE[:200]):
            self.before.write_bytes(bad.encode())
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                compare(self.before, self.after, 48, 16)

    def test_reject_elf_mismatch_overlap_holes_and_overflow(self):
        for sizes in [(47, 16), (48, 17), (48.0, 16), (None, 16)]:
            with self.subTest(sizes=sizes), self.assertRaises(ValueError):
                compare(self.before, self.after, *sizes)
        for old, new in [('0x1804', '0x1803'), ('0x1804', '0x1805'), ('0x180a', '0x1800'),
                         ('0x180a 0x6', '0x180a 0x7'), ('0x180a 0x6', '0x180a 0x5')]:
            self.after.write_bytes(AFTER.replace(old, new).encode())
            with self.subTest(new=new), self.assertRaises(ValueError):
                compare(self.before, self.after, 48, 16)


if __name__ == '__main__':
    unittest.main()
