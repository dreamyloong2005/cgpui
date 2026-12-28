"""Synthetic CG1 readback checks. No windows or GPU needed."""
from dataclasses import replace
from pathlib import Path
from struct import unpack
from tempfile import TemporaryDirectory
import unittest
import zlib

from preview_client_fixture_test import FRAME, read
from preview_bar import bar_region, check_bar

FILL = (20, 26, 40)
BLUE = bytes((0, 0, 255, 255))


def capture(encoding='linear', dpi=1.25, percent=25):
    width, height = int(400 * dpi), int(240 * dpi)
    fields = FRAME.replace('dpi=1.25', f'dpi={dpi}').replace('percent=25', f'percent={percent}')
    fields += f' width={width} height={height} encoding={encoding}'
    rgba = bytes((79, 90, 110, 255) if encoding == 'srgb' else (*FILL, 255))
    left, split, right = (round(v * dpi) for v in (150, 150 + percent, 250))
    row = rgba * (split - left) + BLUE * (right - split)
    image = bytearray(4 * width * height)
    for y in range(round(96 * dpi), round(116 * dpi)):
        offset = 4 * (y * width + left)
        image[offset:offset+len(row)] = row
    return read('capture', fields, bytes(image), True)


def alter(reply, x, y, rgba):
    image = bytearray(reply.pixels)
    i = 4 * (y * int(reply.fields['width']) + x)
    image[i:i+4] = bytes(rgba)
    return replace(reply, pixels=bytes(image))


class PreviewBarTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory()))

    def test_scaled_transfer_and_exclusions(self):
        for encoding in ('linear', 'srgb'):
            for percent in (25, 75):
                for dpi, checked in [(1, 96 * 18), (1.25, 120 * 23), (1.5, 145 * 28)]:
                    with self.subTest(encoding=encoding, percent=percent, dpi=dpi):
                        reply = capture(encoding, dpi, percent)
                        reply = alter(reply, round((150 + percent) * dpi), int(100 * dpi), (1, 1, 1, 0))
                        result = check_bar(reply, FILL, self.root)
                        self.assertEqual((result['checked'], result['mismatched']), (checked, 0))
                        self.assertEqual(result['encoding'], encoding)
        self.assertFalse(list(self.root.iterdir()))

    def test_tolerance_and_mismatch_images_preserve_only_crop(self):
        reply = alter(capture(), 189, 121, (22, 24, 42, 253))
        self.assertEqual(bar_region(reply), ([189, 121, 122, 23], 218.75))
        self.assertEqual(check_bar(reply, FILL, self.root)['mismatched'], 0)
        reply = alter(reply, 190, 121, (*FILL, 252))
        reply = alter(reply, 310, 143, (3, 0, 255, 255))
        result = check_bar(reply, FILL, self.root)
        self.assertEqual((result['mismatched'], result['tolerance'], result['ignored']), (2, 2, 46))

        def rows(name):
            png = (self.root / (name + '.png')).read_bytes()
            self.assertEqual(unpack('>II', png[16:24]), (122, 23))
            self.assertIn(b'gAMA', png)
            data = zlib.decompress(png.split(b'IDAT', 1)[1])
            self.assertEqual(len(data), 23 * 489)
            return b''.join(data[i+1:i+489] for i in range(0, len(data), 489))

        self.assertEqual(rows('expected'), (bytes((*FILL, 255)) * 30 + BLUE * 92) * 23)
        self.assertEqual(rows('actual')[:8], bytes((22, 24, 42, 253, *FILL, 252)))
        diff = rows('diff')
        self.assertEqual(diff[:8], bytes((0, 0, 0, 255, 255, 0, 255, 255)))
        self.assertEqual(diff[-4:], bytes((255, 0, 255, 255)))
        self.assertEqual(diff[29*4:31*4], bytes((128, 128, 128, 255)) * 2)

    def test_srgb_expected_bytes_and_no_overwrite(self):
        result = check_bar(capture('srgb'), (255, 0, 0), self.root)
        self.assertEqual(result['mismatched'], 29 * 23)
        evidence = {p: p.read_bytes() for p in self.root.iterdir()}
        self.assertEqual(len(evidence), 3)
        self.assertTrue(all(b'sRGB' in data for data in evidence.values()))
        with self.assertRaises(FileExistsError):
            check_bar(capture('srgb'), (0, 255, 0), self.root)
        self.assertEqual(evidence, {p: p.read_bytes() for p in self.root.iterdir()})

    def test_unavailable_or_out_of_scene_capture_writes_nothing(self):
        reply = capture()
        grouped = {'demo/controls': '100,148,200,24', 'editing': '0', 'children': 'demo/slider:slider'}
        for extra in [grouped, {'demo/value': 'private'}, {'encoding': 'private'}, {'percent': '33'},
                      {'dpi': '1'}, {'viewport': '100,100'}, {'demo/bar': '150,97,100,20'},
                      {'demo/bar': '150,96,99,20'}, {'demo/slider': '100,106,200,24'},
                      {'demo/bar': 'private'}, {'viewport': 'inf,240'}]:
            with self.subTest(extra=extra), self.assertRaisesRegex(ValueError, '^(?!.*private)'):
                check_bar(replace(reply, fields=reply.fields | extra), FILL, self.root)
        for invalid in (replace(reply, pixels=reply.pixels[:-1]), replace(reply, status='readback')):
            with self.assertRaises(ValueError):
                check_bar(invalid, FILL, self.root)
        for color in [(0, 0), (None, 0, 0), (-1, 0, 0), (True, 0, 0), (0, 0, 256)]:
            with self.assertRaises(ValueError):
                check_bar(reply, color, self.root)
        self.assertFalse(list(self.root.iterdir()))


if __name__ == '__main__':
    unittest.main()
