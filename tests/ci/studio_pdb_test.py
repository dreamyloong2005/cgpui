"""Synthetic PE/MSF pairs, independent of a Windows linker and native tools."""
from pathlib import Path
from struct import pack, pack_into
import sys
import unittest
from uuid import UUID

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts" / "ci"))
from size_tools.studio_pdb import verify_pdb


NAME = "lab_studio.pdb"
GUID = UUID("12345678-9abc-def0-1234-567890abcdef")
AGE = 3
DEBUG = 64 + 24 + 112 + 6 * 8
TABLE = 64 + 24 + 240
ENTRY = 1024 + 28
RSDS = 1152


def image(name=NAME, age=AGE, guid=GUID):
    data = bytearray(1536)
    data[:2] = b"MZ"
    pack_into("<I", data, 60, 64)
    pack_into("<4sHH", data, 64, b"PE\0\0", 0x8664, 2)
    pack_into("<HHH", data, 84, 240, 0x22, 0x20b)
    pack_into("<I", data, 88 + 108, 16)
    pack_into("<II", data, DEBUG, 8192, 56)
    pack_into("<8sIIII", data, TABLE, b".text", 512, 4096, 512, 512)
    pack_into("<8sIIII", data, TABLE + 40, b".rdata", 480, 8192, 512, 1024)
    pack_into("<IIII", data, 1024 + 12, 13, 4, 8500, 1332)
    payload = pack("<4s16sI", b"RSDS", guid.bytes_le, age) + name.encode() + b"\0"
    pack_into("<IIII", data, ENTRY + 12, 2, len(payload), 8192 + RSDS - 1024, RSDS)
    data[RSDS:RSDS + len(payload)] = payload
    return bytes(data)


def pdb(size=512, age=AGE, guid=GUID):
    # Non-contiguous, reversed directory pages. Stream 0 is nonempty, stream
    # 1 spans two pages, stream 2 has one page, then a nil and empty streams.
    data = bytearray(10 * size)
    count = size // 4 - 2
    directory = pack("<5I", count, 12, size + 32, 10, 0xffffffff) + bytes(4 * (count - 4))
    directory += pack("<4I", 4, 6, 7, 9)
    magic = b"Microsoft C/C++ MSF 7.00\r\n\x1aDS\0\0\0"
    pack_into("<32s6I", data, 0, magic, size, 2, 10, len(directory), 0, 3)
    pack_into("<II", data, 3 * size, 8, 5)
    data[8 * size:9 * size] = directory[:size]
    data[5 * size:5 * size + 12] = directory[size:]
    pack_into("<3I16s", data, 6 * size, 20000404, 121, age, guid.bytes_le)
    return bytes(data)


def change(data, offset, value):
    copy = bytearray(data)
    pack_into("<I", copy, offset, value)
    return bytes(copy)


class PdbTests(unittest.TestCase):
    def test_fragmented_directory_and_guid_byte_order(self):
        for size in (512, 4096):
            with self.subTest(size=size):
                result = verify_pdb(image(), pdb(size), NAME)
                self.assertEqual((result["guid"], result["age"], result["name"]), (str(GUID), AGE, NAME))

    def test_mismatched_or_missing_identity(self):
        other = UUID(int=128)
        for exe, symbols in ((image(), pdb(age=AGE + 1)), (image(guid=other), pdb()),
                             (image(age=0), pdb(age=0)), (image(guid=UUID(int=0)), pdb(guid=UUID(int=0))),
                             (image("other.pdb"), pdb()), (image(), b"noise" + GUID.bytes_le)):
            with self.assertRaises(ValueError):
                verify_pdb(exe, symbols, NAME)

    def test_basename_and_terminator(self):
        for name in ("", "lab.exe", "C:lab.pdb", r"C:\temp\lab.pdb", "../lab.pdb", "a\0b.pdb"):
            with self.subTest(name=name), self.assertRaises(ValueError):
                verify_pdb(image(name), pdb(), name)
        for exe in (image(NAME + "\0extra"), image(NAME + "x"), image().replace(NAME.encode() + b"\0", NAME.encode() + b"x")):
            with self.assertRaises(ValueError):
                verify_pdb(exe, pdb(), NAME)

    def test_missing_duplicate_and_out_of_bounds_codeview(self):
        exe = image()
        for offset, value in ((64 + 4, 0x2014c), (DEBUG, 0), (DEBUG + 4, 28),
                              (1024 + 12, 2), (ENTRY + 12, 13), (RSDS, 0),
                              (ENTRY + 16, 24), (ENTRY + 16, 2**32 - 1), (ENTRY + 20, 8321),
                              (ENTRY + 24, 1536), (TABLE + 40 + 8, 130), (TABLE + 12, 8320)):
            with self.subTest(offset=offset, value=value), self.assertRaises(ValueError):
                verify_pdb(change(exe, offset, value), pdb(), NAME)

    def test_invalid_superblock_map_and_streams(self):
        symbols = pdb()
        for bad in (symbols[:40], symbols[:-1], symbols + b"\0"):
            with self.assertRaises(ValueError):
                verify_pdb(image(), bad, NAME)
        directory, blocks = 8 * 512, 5 * 512
        for offset, value in ((0, 0), (32, 0), (36, 3), (40, 9), (44, 0xffffffff), (44, 520),
                              (52, 10), (52, 2), (3 * 512, 3), (3 * 512 + 4, 8),
                              (directory, 1), (directory, 0xffffffff), (directory + 8, 27),
                              (directory + 8, 0xffffffff), (directory + 8, 0xfffffffe),
                              (blocks, 10), (blocks + 4, 6), (blocks + 4, 8), (blocks + 8, 7)):
            with self.subTest(offset=offset, value=value), self.assertRaises(ValueError):
                verify_pdb(image(), change(symbols, offset, value), NAME)


if __name__ == "__main__":
    unittest.main()
