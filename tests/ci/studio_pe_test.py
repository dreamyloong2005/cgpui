"""Only COFF and declared IMAGE_DEBUG_DIRECTORY stamps may change on a map relink."""
from hashlib import sha256
from pathlib import Path
from struct import pack_into
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools.studio_pe import verify_relink


COFF = 64
OPTIONAL = COFF + 24
DEBUG = OPTIONAL + 112 + 6 * 8
TABLE = OPTIONAL + 240
DATA = 1024 + 32


def image(stamp, entries=2):
    data = bytearray(1536)
    data[:2] = b'MZ'
    pack_into('<I', data, 60, COFF)
    pack_into('<4sHHI', data, COFF, b'PE\0\0', 0x8664, 2, stamp)
    pack_into('<HHH', data, COFF + 20, 240, 0x22, 0x20b)
    pack_into('<I', data, OPTIONAL + 108, 16)
    pack_into('<8sIIII', data, TABLE, b'.text', 512, 4096, 512, 512)
    pack_into('<8sIIII', data, TABLE + 40, b'.rdata', 480, 8192, 512, 1024)
    pack_into('<I', data, 520, 0x11223344)  # Same value as the COFF stamp, but code.
    if entries:
        pack_into('<II', data, DEBUG, 8192 + 32, entries * 28)
        for i in range(entries):
            pack_into('<IIHHIIII', data, DATA + i * 28, 0, stamp, 0, 0, 13, 4, 8500, 1332)
    return bytes(data)


def change(data, offset, value, fmt='<I'):
    copy = bytearray(data)
    pack_into(fmt, copy, offset, value)
    return bytes(copy)


class RelinkTests(unittest.TestCase):
    def test_normalized_hash_for_zero_one_or_multiple_debug_entries(self):
        for entries in (0, 1, 2):
            before = image(0x11223344, entries)
            after = image(0x55667788, entries)
            expected = sha256(image(0, entries)).hexdigest()
            self.assertEqual(verify_relink(before, after), expected)
            self.assertEqual(verify_relink(before, before), expected)
        without_debug = [change(image(stamp, 0), OPTIONAL + 108, 6) for stamp in (0, 1, 2)]
        self.assertEqual(verify_relink(*without_debug[1:]), sha256(without_debug[0]).hexdigest())

    def test_reject_any_non_timestamp_byte_change(self):
        before, after = image(0x11223344), image(0x55667788)
        for offset in (COFF + 12, OPTIONAL + 64, 520, DEBUG, DATA, DATA + 8, 1528):
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                verify_relink(before, change(after, offset, 0x55667788))
        for other in (after[:-1], after + b'\0'):
            with self.assertRaises(ValueError):
                verify_relink(before, other)

    def test_inconsistent_stamps_fail_in_both_inputs(self):
        for offset in (COFF + 8, DATA + 4, DATA + 28 + 4):
            inconsistent = change(image(1), offset, 2)
            for pair in ((image(1), inconsistent), (inconsistent, image(1)), (inconsistent, inconsistent)):
                with self.assertRaises(ValueError):
                    verify_relink(*pair)

    def test_invalid_headers_and_ambiguous_or_unbacked_debug_records(self):
        original = image(1)
        bad = [b'bad', original[:128], original[:1300],
               change(original, COFF + 4, 0x14c, '<H'), change(original, COFF + 20, 96, '<H'),
               change(original, COFF + 22, 0x2022, '<H'), change(original, COFF + 22, 0, '<H'),
               change(original, OPTIONAL, 0x10b, '<H'), change(original, OPTIONAL + 108, 17),
               change(original, DEBUG, 0), change(original, DEBUG + 4, 0),
               change(original, DEBUG + 4, 27), change(original, DEBUG, 8192 + 444),
               change(original, TABLE + 40 + 16, 72), change(original, TABLE + 12, 8192),
               change(original, DEBUG, 0xfffffff0), change(original, DATA + 28, 1)]
        for index, data in enumerate(bad):
            with self.subTest(index=index), self.assertRaises(ValueError):
                verify_relink(data, data)


if __name__ == '__main__':
    unittest.main()
