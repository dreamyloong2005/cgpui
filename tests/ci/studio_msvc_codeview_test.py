"""Offline C13 checks. COFF markers alone are not proof of a usable line table."""
from hashlib import sha256
from pathlib import Path
from struct import pack
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools import studio_msvc_codeview as cv


A = 'obj/vendor_plutovg/1234abcd/source/a.obj'
B = 'obj/cgpui_core/ab123def/__ws/src/core/b.obj'
C13 = pack('<I', 4)
TYPES = (b'.debug$T', C13 + pack('<HHI', 6, 0x1001, 0x74))
SYMBOL = pack('<IIHHI', 0xf1, 8, 6, 0x1101, 0)
SYMBOLS = (b'.debug$S', C13 + SYMBOL)
HEADER = pack('<IHHI', 0, 0, 0, 48)
BLOCK = pack('<IIIII', 0, 1, 20, 0, 123)


def lines(body=HEADER + BLOCK):
    return pack('<II', 0xf2, len(body)) + body


def coff(*sections):
    """Simple COFF with one symbol, ordinary section pointers and no long names."""
    first = 20 + 40 * len(sections)
    data = bytearray()
    table = bytearray()
    for name, raw in sections:
        table += pack('<8s8xII16x', name, len(raw), first + len(data))
        data += raw
    head = pack('<HHIIIHH', 0x8664, len(sections), 42, first + len(data), 1, 0, 0)
    return head + table + data + bytes(18) + pack('<I', 4)


class CodeViewTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory())).resolve()

    def stage(self, raw, name=A):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(raw)
        return {name: dict(language='c' if name == A else 'c++', bytes=len(raw), sha256=sha256(raw).hexdigest())}

    def test_count_objects_not_subsections_and_allow_no_code(self):
        col_header = pack('<IHHI', 0, 0, 1, 48)
        cols = pack('<IIIIIHH', 0, 1, 24, 0, 55, 2, 4)
        first = self.stage(coff(TYPES, SYMBOLS))
        second = self.stage(coff(SYMBOLS, TYPES, (b'.debug$S', C13 + lines() + lines(col_header + cols))), B)
        self.assertEqual(cv.check_objects(self.root, first | second),
                         dict(objects=2, objects_with_lines=1, line_subsections=2, symbol_sections=3, type_sections=2))

    def test_headers_and_section_bounds(self):
        valid = coff(TYPES, SYMBOLS)
        aliased = coff(TYPES, SYMBOLS, SYMBOLS)
        aliased = aliased[:120] + aliased[80:84] + aliased[124:]
        cases = [b'', valid[:20], valid[:-1], b'\x4c\x01' + valid[2:], coff(SYMBOLS), coff(TYPES),
                 coff(TYPES, (b'.text', SYMBOLS[1])), coff(TYPES, TYPES, SYMBOLS), aliased]
        # Out of range, inside the table and overlapping the type section.
        for pointer in (0xffffffff, 32, 100):
            cases.append(valid[:80] + pack('<I', pointer) + valid[84:])
        for raw in cases:
            with self.subTest(raw=raw[:40]), self.assertRaises(ValueError):
                cv.check_objects(self.root, self.stage(raw))

    def test_bad_stream_signature_type_records_or_symbols(self):
        for stream in (C13, bytes(4) + TYPES[1][4:], C13 + pack('<HH', 15, 0x1001),
                       TYPES[1] + b'\x00', C13 + bytes(4)):
            with self.subTest(stream=stream), self.assertRaises(ValueError):
                cv.check_objects(self.root, self.stage(coff(SYMBOLS, (b'.debug$T', stream))))
        for stream in (C13, bytes(4) + SYMBOL, C13 + SYMBOL[:-1], C13 + SYMBOL + b'\xff',
                       C13 + pack('<II', 0xf1, 0xffffffff)):
            with self.subTest(stream=stream), self.assertRaises(ValueError):
                cv.check_objects(self.root, self.stage(coff(TYPES, (b'.debug$S', stream))))

    def test_type_server_reference_is_not_an_embedded_type_stream(self):
        server = pack('<HH16sI8s', 30, 0x1515, bytes(16), 1, b'ref.pdb')
        with self.assertRaisesRegex(ValueError, 'type server'):
            cv.check_objects(self.root, self.stage(coff(SYMBOLS, (b'.debug$T', C13 + server))))

    def test_opaque_marker_or_bad_symbol_record_is_not_a_symbol_table(self):
        for data in (bytes(8), lines(), pack('<II', 0xf1, 0),
                     pack('<IIHHI', 0xf1, 8, 8, 0x1101, 0)):
            with self.subTest(data=data), self.assertRaises(ValueError):
                cv.check_objects(self.root, self.stage(coff(TYPES, (b'.debug$S', C13 + data))))
        # Unlike LF types, symbol records may be packed; subsections still use four-byte alignment.
        packed = pack('<IIHHBHH3x', 0xf1, 9, 3, 0x1101, 1, 2, 6)
        record = self.stage(coff(TYPES, (b'.debug$S', C13 + packed + lines())))
        self.assertEqual(cv.check_objects(self.root, record)['line_subsections'], 1)

    def test_bad_line_lengths_and_blocks(self):
        for body in (b'', HEADER, HEADER + BLOCK[:-4], HEADER + BLOCK + BLOCK[:-1],
                     HEADER + pack('<III', 0, 0, 12), HEADER + pack('<III', 0, 1, 12),
                     HEADER + pack('<III', 0, 0xffffffff, 12), HEADER + BLOCK + bytes(4),
                     pack('<IHHI', 0, 1, 1, 48) + BLOCK):
            raw = coff(TYPES, (b'.debug$S', C13 + SYMBOL + lines(body)))
            with self.subTest(body=body), self.assertRaises(ValueError):
                cv.check_objects(self.root, self.stage(raw))

    def test_metadata_identity_before_acceptance(self):
        record = self.stage(coff(SYMBOLS, TYPES))[A]
        for patch_args in (dict(language='asm'), dict(bytes=True), dict(bytes=record['bytes'] + 1),
                           dict(sha256='0' * 64)):
            with self.subTest(changed=patch_args), self.assertRaises(ValueError):
                cv.check_objects(self.root, {A: dict(record, **patch_args)})
        for records in ({}, None, {B: record}, {A: None}, {A: record, A.replace('1234abcd', 'deadbeef'): record}):
            with self.assertRaises(ValueError):
                cv.check_objects(self.root, records)
        with self.assertRaises(ValueError):
            cv.check_objects(Path('.'), {A: record})
        with patch.object(Path, 'read_bytes', side_effect=AssertionError('unexpected read')):
            for name in ('../a.obj', '/a.obj', A.replace('source', '..'), A.replace('.obj', '.exe')):
                with self.subTest(name=name), self.assertRaises(ValueError):
                    cv.check_objects(self.root, {name: record})


if __name__ == '__main__':
    unittest.main()
