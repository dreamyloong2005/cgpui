"""Exercise MSVC container recognition without executing a toolchain."""
from hashlib import sha256
from pathlib import Path
from struct import pack
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts' / 'ci'))
from size_tools.studio_msvc_objects import object_kinds

A = 'obj/vendor_plutovg/1234abcd/source/a.obj'
B = 'obj/cgpui_core/ab123def/__ws/src/core/b.obj'


def coff(machine=0x8664, section=b'.text'):
    # One section (four bytes), one symbol and an empty string table.
    head = pack('<HHIIIHH', machine, 1, 42, 64, 1, 0, 0)
    table = pack('<8s8xII16x', section, 4, 60)
    return head + table + b'code' + bytes(18) + pack('<I', 4)


def ltcg(body=None):
    payload = coff(0x0c13, b'.cil$fg') if body is None else body
    class_id = bytes.fromhex('38 fe b3 0c a5 d9 ab 4d ac 9b d6 b6 22 26 53 c2')
    return pack('<HHHHI16sI', 0, 65535, 1, 0x8664, 42, class_id, len(payload)) + payload


def patch(data, at, replacement):
    return data[:at] + replacement + data[at+len(replacement):]


class ObjectTests(unittest.TestCase):
    def setUp(self):
        self.target = Path(self.enterContext(TemporaryDirectory())).resolve()

    def obj(self, data, name=A):
        path = self.target / name
        path.parent.mkdir(exist_ok=True, parents=True)
        path.write_bytes(data)
        return {name: dict(bytes=len(data), sha256=sha256(data).hexdigest(), language='c' if name == A else 'c++')}

    def check(self, records, profile='release'):
        return object_kinds(self.target, records, profile=profile)

    def test_profile_and_language_matrix(self):
        for profile in ('release', 'ship-size', 'ship-gw', 'ship-lto'):
            is_lto = profile == 'ship-lto'
            for data in (coff(), ltcg()):
                rows = self.obj(data) | self.obj(data, B)
                if is_lto == (data == ltcg()):
                    self.assertEqual(self.check(rows, profile), {'ltcg' if is_lto else 'coff': 2})
                else:
                    with self.assertRaises(ValueError):
                        self.check(rows, profile)
            with self.assertRaises(ValueError):
                self.check(self.obj(coff()) | self.obj(ltcg(), B), profile)

    def test_wrong_anonymous_header_or_payload(self):
        bigobj_id = bytes.fromhex('c7 a1 ba d1 ee ba a9 4b af 20 fa f6 6a a4 dc b8')
        for pos, replacement in ((0, b'\x01'), (2, b'\0'), (4, b'\0'), (4, b'\x02'), (6, b'\x4c\x01'),
                                 (12, bigobj_id), (27, b'\0'), (28, pack('<I', 0)), (28, pack('<I', 999)),
                                 (32 + 36, bytes(4)), (32 + 40, pack('<I', 200))):
            with self.subTest(pos=pos), self.assertRaises(ValueError):
                self.check(self.obj(patch(ltcg(), pos, replacement)), 'ship-lto')
        for body in (b'', b'.cil$fg', coff(), coff(0x0c13), coff(0x8664, b'.cil$fg')):
            with self.assertRaises(ValueError):
                self.check(self.obj(ltcg(body)), 'ship-lto')

    def test_unsupported_coff_or_truncated_records(self):
        for pos, replacement in ((0, b'\x4c\x01'), (2, bytes(2)), (2, b'\xff\xff'), (8, bytes(4)),
                                 (12, b'\xff'*4), (16, b'\x01'), (18, b'\x02'), (82, b'\xff')):
            with self.subTest(pos=pos), self.assertRaises(ValueError):
                self.check(self.obj(patch(coff(), pos, replacement)))
        for data, profile in ((coff(), 'release'), (ltcg(), 'ship-lto')):
            for length in (0, 3, 19, 31, len(data) - 1):
                with self.assertRaises(ValueError):
                    self.check(self.obj(data[:length]), profile)

    def test_missing_stale_or_invalid_input(self):
        record = self.obj(coff())[A]
        for rows in ({}, {A: None}, {A: {}}, {A: dict(record, language='asm')}, {A: dict(record, bytes=87)},
                     {A: dict(record, bytes=86.0)}, {A: dict(record, sha256='a'*64)}, {B: record},
                     {A.replace('/a.obj', '/../a.obj'): record}, {A: record, A.upper(): record}):
            with self.assertRaises(ValueError):
                self.check(rows)
        with self.assertRaises(ValueError):
            self.check({A: record}, 'unknown')
        (self.target / A).write_bytes(patch(coff(), 61, b'X'))
        with self.assertRaises(ValueError):
            self.check({A: record})

    def test_redirected_object_with_the_correct_hash(self):
        records = self.obj(coff())
        original = self.target / A
        sibling = original.with_suffix('.copy')
        sibling.write_bytes(original.read_bytes())
        original.unlink()
        try:
            original.symlink_to(sibling)
        except OSError:
            self.skipTest('Requires symbolic links')
        with self.assertRaises(ValueError):
            self.check(records)


if __name__ == '__main__':
    unittest.main()
