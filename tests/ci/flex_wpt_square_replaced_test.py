"""Adversarial checks for replacement images and before/after diagram inputs."""
import base64
from pathlib import Path
import struct
import sys
from types import SimpleNamespace
import unittest
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import square_replaced, square_mutations, square_raster


def png(alpha=0, sample=0):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag+data))
    header = struct.pack(">IIBBBBB", 8, 1, 1, 3, 0, 0, 0)
    raw = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"PLTE", bytes(3)) +
           chunk(b"tRNS", bytes([alpha])) + chunk(b"IDAT", zlib.compress(bytes([0, sample]))) +
           chunk(b"IEND", b""))
    return "data:image/png;base64," + base64.b64encode(raw).decode()


class ReplacedTests(unittest.TestCase):
    def test_transparent_palette_indices_checked(self):
        self.assertEqual(square_replaced.transparent(png()), (dict(image_width=8, image_height=1), None))
        for data in (png(alpha=1), png(sample=32), png()[:-4]):
            with self.assertRaises(ValueError):
                square_replaced.transparent(data)

    def test_only_one_full_viewport_rect(self):
        node = dict(image=dict(svg_ratio_only=True, image_width=100, image_height=50))
        fixture = SimpleNamespace(nodes=[node], stack=[0], images={})
        rect = dict(width="100%", height="50", fill="green")
        with self.assertRaises(ValueError):
            square_replaced.rect(fixture, dict(rect, width="98"))
        square_replaced.rect(fixture, rect)
        self.assertEqual(fixture.images, {0: 0x008000})
        with self.assertRaises(ValueError):
            square_replaced.rect(fixture, rect)

    def test_height_mutation_does_not_erase_earlier_resize(self):
        nodes = [dict(attrs={"id": "box"})]
        script = "document.body.offsetTop;box.style.width='77px';document.body.offsetTop;box.style.height='59px';"
        first, middle, last = square_mutations.snapshots(script, nodes)
        self.assertNotIn("style_changes", first[0])
        self.assertEqual(middle[0]["style_changes"], [["width", "77px"]])
        self.assertEqual(last[0]["style_changes"], [["width", "77px"], ["height", "59px"]])
        with self.assertRaises(ValueError):
            square_mutations.snapshots(script + "unsupported();", nodes)

    def test_forced_layout_before_loading_uses_pending_image(self):
        nodes = [dict(tag="img", image=dict(image_width=53, image_height=22))]
        first, last = square_mutations.snapshots("document.body.offsetTop;", nodes)
        self.assertEqual(first[0]["image"], dict(pending_image=True))
        self.assertEqual(last, nodes)
        with self.assertRaises(ValueError):
            square_mutations.snapshots("document.body.offsetTop;", nodes*2)

    def test_padding_uses_native_parent_inline_axis(self):
        frames = [[0, 0, 80, 160], [0, 0, 45, 50]]
        ink = [dict(fill=None, edges={}), dict(fill=5, edges={}, parent=0, image_padding=["5%", True])]
        self.assertEqual(square_raster.draw(frames, ink, 0, 0), [[8, 0, 37, 50, 5]])
        ink[1]["stack"] = True
        ink[0]["fill"] = 4
        with self.assertRaisesRegex(ValueError, "overlapping"):
            square_raster.draw(frames, ink, 0, 0)
