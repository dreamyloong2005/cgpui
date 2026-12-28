"""Synthetic x64 PE exception tables only. No executable or external tools."""
from pathlib import Path
from struct import pack_into
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools.studio_msvc_ranges import text_ranges


BASE = 0x140000000
PE = 64
OPT = PE + 24
DIRECTORY = OPT + 112 + 3 * 8
TEXT = OPT + 240
PDATA = TEXT + 40
XDATA = PDATA + 40
ROWS = 1024 + 32
RANGES = [(0x1010, 0x1040), (0x1040, 0x10a0), (0x1110, 0x11e0)]


def image():
    data = bytearray(2048)
    data[:2] = b'MZ'
    pack_into('<I', data, 60, PE)
    pack_into('<4sHH', data, PE, b'PE\0\0', 0x8664, 3)
    pack_into('<HHH', data, PE + 20, 240, 0x22, 0x20b)
    pack_into('<Q', data, OPT + 24, BASE)
    pack_into('<II', data, OPT + 56, 0x4000, 512)
    pack_into('<I', data, OPT + 108, 16)
    pack_into('<II', data, DIRECTORY, 0x2020, 12 * len(RANGES))
    pack_into('<8sIIII', data, TEXT, b'.text', 480, 0x1000, 512, 512)
    pack_into('<I', data, TEXT + 36, 0x60000020)
    pack_into('<8sIIII', data, PDATA, b'.pdata', 80, 0x2000, 512, 1024)
    pack_into('<8sIIII', data, XDATA, b'.xdata', 256, 0x3000, 512, 1536)
    for i, (a, b) in enumerate(RANGES):
        pack_into('<III', data, ROWS + i * 12, a, b, 0x30fc if i else 0x3000)
    return bytes(data)


def change(offset, value, fmt='<I'):
    data = bytearray(image())
    pack_into(fmt, data, offset, value)
    return bytes(data)


class MsvcRanges(unittest.TestCase):
    def reject(self, *cases):
        for i, case in enumerate(cases):
            with self.subTest(case=i), self.assertRaises(ValueError):
                text_ranges(case)

    def test_half_open_exact_extents_keep_gaps_and_adjacent_rows(self):
        expected = dict(image_base=BASE, text_section=1, text_rva=0x1000,
                        virtual_bytes=480, file_bytes=512, ranges=RANGES)
        self.assertEqual(text_ranges(image()), expected)
        # The optional data directory, not a section name or raw size, defines the rows.
        self.assertEqual(text_ranges(change(PDATA, b'.other', '<8s')), expected)
        self.assertEqual(text_ranges(change(DIRECTORY + 4, 12))['ranges'], RANGES[:1])
        self.assertEqual(text_ranges(change(ROWS, 0x1000))['ranges'][0], (0x1000, 0x1040))

    def test_text_number_comes_from_physical_section_order(self):
        data = bytearray(image())
        data[TEXT:PDATA], data[PDATA:XDATA] = data[PDATA:XDATA], data[TEXT:PDATA]
        data[512:1024], data[1024:1536] = data[1024:1536], data[512:1024]
        pack_into('<I', data, TEXT + 20, 512)
        pack_into('<I', data, PDATA + 20, 1024)
        self.assertEqual(text_ranges(bytes(data)), dict(text_ranges(image()), text_section=2))

    def test_headers_and_section_extents(self):
        self.reject(b'bad', image()[:200], image()[:-1], change(PE + 4, 0x14c, '<H'),
                    change(OPT, 0x10b, '<H'), change(OPT + 108, 3), change(OPT + 108, 17),
                    change(OPT + 24, 0, '<Q'), change(OPT + 24, 2**64 - 1, '<Q'),
                    change(OPT + 56, 0x3100), change(OPT + 60, 128), change(OPT + 60, 1024),
                    change(TEXT, b'.other', '<8s'), change(XDATA, b'.text', '<8s'),
                    change(TEXT + 36, 0x40000020), change(TEXT + 8, 0),
                    change(TEXT + 8, 513), change(TEXT + 16, 479), change(TEXT + 12, 256),
                    change(PDATA + 20, 1020), change(XDATA + 12, 0x2000),
                    change(XDATA + 12, 0xfffffff0))

    def test_directory_is_complete_well_aligned_and_file_backed(self):
        self.reject(*(change(DIRECTORY, rva) for rva in (0, 0x2021, 0x2030, 0x2800, 0xfffffff0)),
                    *(change(DIRECTORY + 4, size) for size in (0, 11, 13, 60, 0xfffffffc)),
                    change(PDATA + 8, 67), change(PDATA + 16, 67))

    def test_ranges_require_valid_total_order_and_boundaries(self):
        reversed_rows = bytearray(image())
        reversed_rows[ROWS:ROWS+12], reversed_rows[ROWS+12:ROWS+24] = (
            reversed_rows[ROWS+12:ROWS+24], reversed_rows[ROWS:ROWS+12])
        self.reject(bytes(reversed_rows), change(ROWS, 0xfff), change(ROWS, 0x1040),
                    change(ROWS, 0x1041), change(ROWS + 12, 0x103f),
                    change(ROWS + 28, 0x11e1), change(ROWS + 28, 0xffffffff))

    def test_minimum_unwind_header_must_be_mapped_not_decoded(self):
        self.reject(*(change(ROWS + 8, rva) for rva in (0, 0x3001, 0x3100, 0xfffffffc)),
                    change(XDATA + 8, 255), change(XDATA + 16, 255))


if __name__ == '__main__':
    unittest.main()
