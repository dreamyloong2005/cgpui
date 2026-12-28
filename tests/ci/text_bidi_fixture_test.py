"""Offline checks for the packed Unicode table and corpus driver. No network required."""
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts/dev'))
import check_text_bidi as check
import generate_text_brackets as gen


class TextBidi(unittest.TestCase):
    def test_pinned_data(self):
        with TemporaryDirectory() as tmp:
            for name in gen.PINS:
                (Path(tmp) / name).write_bytes(b'0028; 0029; o\n')
                with self.assertRaisesRegex(ValueError, 'Unicode 15.1.0'):
                    gen.entries(Path(tmp), name)
            with self.assertRaisesRegex(ValueError, 'Unicode 15.1.0'):
                check.corpus(b'05D0;0;0;1;0\n')

    def test_checked_in_table(self):
        header = gen.OUTPUT.read_text('utf8')
        words = [int(w, 16) for w in re.findall(r'0x([0-9a-f]{8})U,', header)]
        mapping = {word >> 16: ((word >> 16) + (word & 8191) - 4096, (word >> 13) & 3)
                   for word in words}
        self.assertEqual(len(mapping), 428)
        brackets = {cp: item for cp, item in mapping.items() if item[1]}
        self.assertEqual(len(brackets), 128)
        self.assertEqual(mapping[ord('<')], (ord('>'), 0))
        self.assertEqual(mapping[ord('(')], (ord(')'), 1))
        self.assertEqual(mapping[0x298f], (0x298e, 1))  # opener is the larger scalar
        self.assertEqual(mapping[0x232a], (0x2329, 2))
        mirrors = {cp: (item[0], 0) for cp, item in mapping.items()}
        self.assertEqual(gen.render(brackets, mirrors), header)

    def test_reject_unpaired_or_unrepresentable_mapping(self):
        for a, b in [(0x10000, 0x10001), (0x40, 0x80), (0x2200, 0x3300)]:
            with self.subTest(a=a), self.assertRaises(ValueError):
                gen.render({}, {a: (b, 0), b: (a, 0)})
        mirrors = {40: (41, 0), 41: (40, 0)}
        for brackets in ({40: (41, 1)}, {40: (41, 2), 41: (40, 2)}, {42: (43, 1)}):
            with self.subTest(brackets=brackets), self.assertRaises(ValueError):
                gen.render(brackets, mirrors)


if __name__ == '__main__':
    unittest.main()
