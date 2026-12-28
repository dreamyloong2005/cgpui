"""Exercise both offline XYZ writers without a GPU or external tile data."""
from pathlib import Path
from struct import unpack_from
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from zipfile import ZipFile, ZIP_STORED
from zlib import crc32, decompress


DEV = Path(__file__).resolve().parents[2] / "scripts/dev"


class MapFixtureTest(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.source = self.root / "offline tiles"
        self.output = self.root / "packed.zip"
        self.source.mkdir()

    def invoke(self, name, *args, success=True):
        result = subprocess.run([sys.executable, "-B", DEV / name, *args],
                                capture_output=True, timeout=20)
        self.assertEqual(result.returncode, 0 if success else 2, result.stderr)

    def pack(self, success=True, credit="Synthetic XYZ test tiles, zooms 3 and 4"):
        self.invoke("pack_map.py", self.source, self.output, "--attribution", credit, success=success)

    def test_probe_contract(self):
        sample = self.root / "sample.zip"
        self.invoke("map_fixture.py", sample)
        with ZipFile(sample) as archive:
            self.assertIsNone(archive.testzip())
            self.assertEqual(len(archive.infolist()), 320)
            # Write the exact canonical paths in reverse order; the packer
            # must not depend on timestamps or filesystem enumeration order.
            for z in (4, 3):
                for x in reversed(range(1 << z)):
                    column = self.source / str(z) / str(x)
                    column.mkdir(parents=True)
                    for y in reversed(range(1 << z)):
                        entry = archive.getinfo(f"{z}/{x}/{y}.png")
                        self.assertEqual(entry.compress_type, ZIP_STORED)
                        data = archive.read(entry)
                        self.check_png(data, z, x, y)
                        (column / f"{y}.png").write_bytes(data)
        self.pack()
        self.assertEqual(self.output.read_bytes(), sample.read_bytes())
        self.pack(False)
        self.assertEqual(self.output.read_bytes(), sample.read_bytes())

    def check_png(self, data, z, x, y):
        self.assertEqual(data[:8], b"\x89PNG\r\n\x1a\n")
        offset = 8
        for kind in (b"IHDR", b"IDAT", b"IEND"):
            length, key = unpack_from(">I4s", data, offset)
            self.assertEqual(key, kind)
            chunk = data[offset + 8:offset + 8 + length]
            self.assertEqual(crc32(key + chunk), unpack_from(">I", data, offset + 8 + length)[0])
            if kind == b"IHDR":
                self.assertEqual(unpack_from(">IIBBBBB", chunk), (256, 256, 8, 2, 0, 0, 0))
            if kind == b"IDAT":
                rgb = bytes((20 + x * 14, 20 + y * 14, 64 if z == 3 else 208))
                self.assertEqual(decompress(chunk), (b"\0" + rgb * 256) * 256)
            offset += 12 + length
        self.assertEqual(offset, len(data))

    def test_invalid_tile_never_publishes(self):
        self.pack(False)  # Empty.
        column = self.source / "3/7"
        column.mkdir(parents=True)
        sample = self.root / "sample.zip"
        self.invoke("map_fixture.py", sample)
        with ZipFile(sample) as archive:
            data = archive.read("3/7/0.png")
        (column / "0.png").write_bytes(data)
        self.pack(False, " ")
        self.invoke("pack_map.py", self.source, self.source / "inside.zip", "--attribution", "X", success=False)
        self.assertFalse((self.source / "inside.zip").exists())
        for name, content in (("8.png", data), ("01.png", data), ("1.PNG", data),
                              ("1.png", bytes(1024 * 1024 + 1)), ("1.png", bytes(len(data)))):
            with self.subTest(name=name):
                tile = column / name
                tile.write_bytes(content)
                self.pack(False)
                self.assertFalse(self.output.exists())
                self.assertEqual(tile.read_bytes(), content)
                tile.unlink()
        self.pack(credit="测量 · Attribution")
        with ZipFile(self.output) as archive:
            self.assertEqual(archive.namelist(), ["3/7/0.png"])
            self.assertEqual(archive.comment.decode(), "测量 · Attribution")
            self.assertEqual(archive.read("3/7/0.png"), data)

    def test_reject_symlinks(self):
        # Keep the target inside this test's scratch folder but outside the
        # source tree. Directory links must not be followed during enumeration.
        other = self.root / "other"
        other.mkdir()
        sample = self.root / "sample.zip"
        self.invoke("map_fixture.py", sample)
        with ZipFile(sample) as archive:
            png = archive.read("3/7/0.png")
        (other / "0.png").write_bytes(png)
        column = self.source / "3/7"
        column.parent.mkdir()
        try:
            column.symlink_to(other, target_is_directory=True)
        except OSError as error:
            self.skipTest(f"symlinks unavailable: {error}")
        self.pack(False)
        self.assertFalse(self.output.exists())
        column.unlink()
        column.mkdir()
        (column / "0.png").symlink_to(other / "0.png")
        self.pack(False)
        self.assertFalse(self.output.exists())
        self.assertEqual((other / "0.png").read_bytes(), png)


if __name__ == "__main__":
    unittest.main()
