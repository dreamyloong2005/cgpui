"""Opaque, unscaled PNG samples must survive native reftest replay."""
from pathlib import Path
import struct
import sys
import unittest
import zlib

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, float_diagrams, image_raster, png, protocol, reftest


def chunk(tag, body):
    return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag+body))


def image(data, width=2, height=1, kind=2):
    header = struct.pack(">IIBBBBB", width, height, 8, kind, 0, 0, 0)
    source = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
              + chunk(b"IDAT", zlib.compress(data)) + chunk(b"IEND", b""))
    return png.describe(source, samples=True)


class RasterTest(unittest.TestCase):
    def setUp(self):
        # PNG filter Sub: second sample adds (-1, +127, +255) to the first.
        self.asset = image(b"\x01\xff\x00\x00\xff\x7f\xff")
        self.command = [5, 3, 2, 1, -1, 2, 0]
        self.case = {"images": [dict(image_width=1, image_height=1), self.asset]}

    def test_exact_samples(self):
        self.assertEqual(self.asset["texels"], "ff0000fe7fff")
        pixels = [[5, 3, 1, 1, 255, 0, 0], [6, 3, 1, 1, 254, 127, 255]]
        under, front = [5, 3, 2, 1, 0, 0, 0], [6, 3, 1, 1, 255, 255, 255]
        self.assertEqual(image_raster.expand(self.case, [under, self.command, front]),
                         [under, *pixels, front])
        data = image(b"\x00" + bytes(3) * 2 + bytes([255]*3), 3)
        self.assertEqual(image_raster.scanlines(data, 10, 20),
                         [[10, 20, 2, 1, 0, 0, 0], [12, 20, 1, 1, 255, 255, 255]])

    def test_no_unverified_or_scaled_pixels(self):
        for commands in ([], [self.command]*2, [[5, 3, 3, 1, -1, 2, 0]],
                         [[*self.command[:5], 1, 0]], [[*self.command[:5], 3, 0]],
                         [[*self.command[:5], 1.5, 0]], [[*self.command[:6], 1]]):
            with self.subTest(commands=commands), self.assertRaises(ValueError):
                image_raster.expand(self.case, commands)
        with self.assertRaises(ValueError):
            image_raster.scanlines(dict(self.asset, texels="0000"), 0, 0)
        self.assertNotIn("texels", image(b"\x00\xff\x00\x00\xff\xff\x00\x00\x00", kind=6))
        self.assertNotIn("texels", image((b"\x00" + bytes(3)*64 + b"rgb") * 64, 65, 64))

    def test_reference_and_test_assets_are_independent(self):
        other = image(b"\x00\xff\x00\x00\xfe\x7f\xfe")
        nodes = [dict(parent=i-1, line=i+1, tag=tag, text="", attrs={})
                 for i, tag in enumerate(("div", "div", "img"))]
        nodes[2]["image"] = self.asset
        ref = [*nodes[:2], dict(nodes[2], image=other)]
        frame = {"width": "4px", "height": "3px", "float": "left",
                 "background-color": "rgb(0, 0, 0)"}
        styles = [{}, dict(frame, display="grid"), {"position": "absolute"}]
        golden = [{}, frame, {}]
        check, = float_diagrams.requests(nodes, styles, ref, golden, "ref.html")
        self.assertEqual(check["images"], [self.asset])
        self.assertEqual(check["children"][0]["image_texels"], True)
        self.assertNotIn("texels", check["children"][0])
        wire = protocol.request(0, check)
        self.assertNotIn(other["texels"], wire)
        self.assertNotIn(self.asset["texels"], cascade.page([dict(nodes=nodes)]))
        self.assertEqual(reftest.compare(check, "")["status"], "failed")
        paint = "64 64 4 3 0 0 0 64 64 2 1 -1 1 0"
        result = reftest.compare(check, paint)
        self.assertEqual((result["status"], result["differing_pixels"]), ("failed", 1))
        good, = float_diagrams.requests(nodes, styles, nodes, golden, "ref.html")
        self.assertEqual(protocol.request(0, good), wire)
        self.assertEqual(reftest.compare(good, paint)["status"], "passed")


if __name__ == "__main__":
    unittest.main()
