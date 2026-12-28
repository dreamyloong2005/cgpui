"""Inspect synthetic v2 vector tiles without using the writer or the C++ decoder."""
from io import BytesIO
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest


WRITER = Path(__file__).resolve().parents[2] / "scripts/dev/vector_map_fixture.py"


def integer(stream):
    value = 0
    for shift in range(0, 35, 7):
        byte = stream.read(1)
        if not byte:
            raise ValueError("truncated integer")
        value |= (byte[0] & 127) << shift
        if byte[0] < 128:
            return value
    raise ValueError("unexpected wide integer")


def message(data):
    # Keep wire types in the numeric keys, e.g. field 3, wire 2 is 26.
    stream = BytesIO(data)
    result = {}
    while stream.tell() < len(data):
        key = integer(stream)
        value = integer(stream)
        if key % 8 == 2:
            size = value
            value = stream.read(size)
            if len(value) != size:
                raise ValueError("truncated field")
        elif key % 8 != 0:
            raise ValueError("unexpected wire type")
        result.setdefault(key, []).append(value)
    return result


def packed(data):
    stream = BytesIO(data)
    while stream.tell() < len(data):
        yield integer(stream)


def paths(data, extent):
    x = y = 0
    path = []
    words = iter(packed(data))
    for command in words:
        op = command % 8
        count = command // 8
        if op == 7 and count == 1:
            yield path, True
            path = []
            continue  # A ring closes without moving x or y.
        if op not in (1, 2) or not count or (op == 1) == bool(path):
            raise ValueError("unexpected path command")
        for _ in range(count):
            dx, dy = next(words), next(words)
            x += -(dx // 2 + 1) if dx % 2 else dx // 2
            y += -(dy // 2 + 1) if dy % 2 else dy // 2
            path.append((x * 256 / extent, y * 256 / extent))
    if path:
        yield path, False


class VectorMapFixtureTest(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name) / "offline vectors"

    def invoke(self, expected=0):
        result = subprocess.run([sys.executable, "-B", WRITER, self.root],
                                capture_output=True, timeout=30)
        self.assertEqual(result.returncode, expected, result.stderr)

    def check_tile(self, data, z, x, y):
        tile = message(data)
        self.assertEqual(set(tile), {26})
        self.assertEqual(len(tile[26]), 3)
        shore = "west" if x >= 2 ** z // 2 else "east"
        extent = 4096 if x % 2 == y % 2 else 8192
        for kind, name in enumerate((b"ports", b"routes", b"land"), 1):
            layer = message(tile[26][kind - 1])
            self.assertEqual(set(layer), {10, 18, 26, 34, 40, 120})
            self.assertEqual((layer[10], layer[40], layer[120]), ([name], [extent], [2]))
            feature, = layer[18]
            f = message(feature)
            self.assertEqual(set(f), {8, 18, 24, 34})
            self.assertEqual((f[8], f[24]), ([kind], [kind]))
            tags, = f[18]
            keys = [key.decode() for key in layer[26]]
            values = []
            for value in map(message, layer[34]):
                self.assertIn(set(value), ({10}, {40}))
                scalar, = next(iter(value.values()))
                values.append(scalar.decode() if 10 in value else scalar)
            self.assertEqual(len(set(values)), len(values))
            indices = list(packed(tags))
            self.assertEqual(len(indices), 2 * len(keys))
            actual = {keys[i]: values[j] for i, j in zip(indices[::2], indices[1::2])}
            expected = {"x": x, "y": y}
            if kind == 3:
                expected["shore"] = shore
            self.assertEqual(actual, expected)
            encoded, = f[34]
            decoded = list(paths(encoded, extent))
            if kind == 1:
                self.assertEqual(next(packed(encoded)), 17)  # MoveTo(2)
                self.assertEqual(decoded, [([(128, 160), (192, 64)], False)])
            elif kind == 2:
                self.assertEqual(next(packed(encoded)), 9)  # MoveTo(1)
                self.assertEqual(decoded, [([(-8, 160), (264, 160)], False)])
            else:
                self.assertEqual(decoded, [
                    ([(16, 16), (240, 16), (240, 240), (16, 240)], True),
                    ([(64, 64), (64, 112), (112, 112), (112, 64)], True)])
                for (ring, _), sign in zip(decoded, (1, -1)):
                    area2 = sum(a * d - b * c for (a, b), (c, d) in zip(ring, ring[1:] + ring[:1]))
                    self.assertGreater(sign * area2, 0)  # y points down.

    def test_all_xyz_tiles(self):
        self.invoke()
        files = set()
        for z in (3, 4):
            for x in range(2 ** z):
                for y in range(2 ** z):
                    path = self.root / f"{z}/{x}/{y}.mvt"
                    files.add(path)
                    with self.subTest(tile=path):
                        self.check_tile(path.read_bytes(), z, x, y)
        self.assertEqual(len(files), 320)
        self.assertEqual(files, {p for p in self.root.rglob("*") if p.is_file()})

    def test_reject_existing_directory(self):
        self.root.mkdir()
        self.invoke(2)
        self.assertEqual(list(self.root.iterdir()), [])
        sample = self.root / "3/0/0.mvt"
        sample.parent.mkdir(parents=True)
        sample.write_bytes(b"keep")
        self.invoke(2)
        self.assertEqual(sample.read_bytes(), b"keep")
        self.assertEqual(list(self.root.rglob("*.mvt")), [sample])


if __name__ == "__main__":
    unittest.main()
