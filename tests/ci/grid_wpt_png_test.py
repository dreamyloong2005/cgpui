"""Small synthetic in-memory WPT images, including damaged and nonuniform cases."""
from pathlib import Path
import struct
import sys
import unittest
import zlib

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support.png import describe

SIGNATURE = b"\x89PNG\r\n\x1a\n"
GREEN = bytes((0, 128, 0))


def chunk(name, data):
    return (struct.pack(">I", len(data)) + name + data +
            struct.pack(">I", zlib.crc32(name + data)))


def image(rows, w=1, h=1, kind=2, depth=8, interlace=0, extra=b"", compressed=None):
    header = struct.pack(">IIBBBBB", w, h, depth, kind, 0, 0, interlace)
    body = compressed if compressed is not None else zlib.compress(rows)
    return (SIGNATURE + chunk(b"IHDR", header) + extra + chunk(b"IDAT", body[:3]) +
            chunk(b"IDAT", body[3:]) + chunk(b"IEND", b""))


class PngTest(unittest.TestCase):
    def test_rgb_and_single_different_pixel(self):
        rows = (b"\x00" + GREEN * 60) * 60
        self.assertEqual(describe(image(rows, 60, 60)),
                         dict(image_width=60, image_height=60, image_r=0, image_g=128, image_b=0))
        self.assertEqual(describe(image(rows[:-1] + b"\x01", 60, 60)),
                         dict(image_width=60, image_height=60))

    def test_palette_uses_real_samples_not_padding_or_unused_colors(self):
        colors = chunk(b"PLTE", GREEN + bytes((0, 255, 0))) + chunk(b"tRNS", bytes((255, 0)))
        opaque = image(b"\x00\x00\x7f", 9, kind=3, depth=1, extra=colors)
        self.assertEqual(describe(opaque)["image_g"], 128)
        transparent = image(b"\x00\x80\x7f", 9, kind=3, depth=1, extra=colors)
        self.assertEqual(describe(transparent), dict(image_width=9, image_height=1))

    def test_rgba_and_color_key(self):
        self.assertEqual(describe(image(b"\x00" + GREEN + b"\xff", kind=6))["image_g"], 128)
        self.assertNotIn("image_g", describe(image(b"\x00" + GREEN + b"\xfe", kind=6)))
        key = chunk(b"tRNS", struct.pack(">HHH", *GREEN))
        self.assertNotIn("image_g", describe(image(b"\x00" + GREEN, extra=key)))

    def test_all_five_row_filters(self):
        # Every decoded row consists of the two identical samples 71,71.
        rows = bytes((0, 71, 71, 1, 71, 0, 2, 0, 0, 3, 36, 0, 4, 0, 0))
        self.assertEqual(describe(image(rows, 2, 5, kind=0)),
                         dict(image_width=2, image_height=5, image_r=71, image_g=71, image_b=71))

    def test_interlace_resets_predictors(self):
        # A 2x2 image uses passes 1, 6 and 7; each starts with Up from black.
        rows = (b"\x02" + GREEN) * 3 + GREEN
        self.assertEqual(describe(image(rows, 2, 2, interlace=1))["image_g"], 128)
        self.assertNotIn("image_g", describe(image(rows[:-1]+b"\x01", 2, 2, interlace=1)))

    def test_reject_damage_even_after_nonuniform_pixels(self):
        good = image(b"\x00" + GREEN)
        damaged = good[:20] + bytes([good[20] ^ 1]) + good[21:]
        for i, data in enumerate([
                b"", good[:-1], good+b"x", damaged, SIGNATURE + chunk(b"IEND", b""),
                image(b"\x00"), image(b"\x00" + GREEN, depth=16), image(b"\x05" + GREEN),
                image(b"\x00\x01\x02\x06\x03\x04", 2, 2, kind=0),
                image(b"\x00\x80", kind=3, depth=1, extra=chunk(b"PLTE", GREEN)),
                image(b"\x00" + GREEN, extra=chunk(b"acTL", b"\x00"*8)),
                image(b"", compressed=b"invalid"),
                image(b"", compressed=zlib.compress(b"\x00" + GREEN) + b"extra")]):
            with self.subTest(i=i), self.assertRaises(ValueError):
                describe(data)

    def test_bounded_inputs_and_inflation(self):
        for i, data in enumerate([image(b"", 0), image(b"", 4096), image(b"", 1024, 1024),
                                  image(b"\x00"*2000000), SIGNATURE + b"\0"*(1 << 20)]):
            with self.subTest(i=i), self.assertRaises(ValueError):
                describe(data)


if __name__ == "__main__":
    unittest.main()
