"""Synthetic CG1 single-slider captures, without a window or rendering backend."""
from dataclasses import replace
from pathlib import Path
from struct import unpack
from tempfile import TemporaryDirectory
import unittest
import zlib

from preview_bar_fixture_test import alter
from preview_client_fixture_test import FRAME, read
from preview_slider import check_slider

FILL = (102, 217, 196)


def capture(encoding='linear', dpi=1, *, delta_width=0):
    width, height = round(400 * dpi) + delta_width, round(240 * dpi)
    fields = FRAME.replace('dpi=1.25', f'dpi={dpi}').replace('100,148,200', '136,148,128')
    fields += (' demo/controls=136,148,128,24 editing=0 children=demo/slider:slider'
               f' width={width} height={height} encoding={encoding}')
    colors = (((20, 26, 40), FILL, (237, 242, 255), (62, 77, 99)) if encoding == 'linear' else
              ((79, 90, 110), (170, 238, 227), (247, 249, 255), (135, 149, 167)))
    background, fill, thumb, track = (bytes((*rgb, 255)) for rgb in colors)
    image = bytearray(background * (width * height))
    for v in range(int(153 * height / 240), round(167 * height / 240)):
        y = (v + .5) * 240 / height - 160
        for u in range(width):
            x = (u + .5) * 400 / width
            if (x - 168) ** 2 + y ** 2 < 49:
                color = thumb
            elif 136 <= x < 168 and abs(y) < 2:
                color = fill
            elif (168 <= x < 262 and abs(y) < 2) or (x - 262) ** 2 + y ** 2 < 4:
                color = track
            else:
                continue
            pos = 4 * (v * width + u)
            image[pos:pos + 4] = color
    return read('capture', fields, bytes(image), True)


class PreviewSliderTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory()))

    def test_scaled_fill_thumb_cap_and_cleared_background(self):
        # At 1.5x the curved right cap masks an extra pixel on both outer rows.
        cases = [(1, [116, 159, 152, 2], 16), (1.25, [145, 199, 190, 2], 16), (1.5, [174, 238, 228, 4], 34)]
        for encoding in ('linear', 'srgb'):
            for dpi, region, ignored in cases:
                with self.subTest(encoding=encoding, dpi=dpi):
                    result = check_slider(capture(encoding, dpi), FILL, self.root)
                    self.assertEqual(result, dict(region=region, checked=region[2] * region[3] - ignored,
                                                  ignored=ignored, mismatched=0, encoding=encoding,
                                                  edge_px=1, tolerance=2))
        reply = capture('srgb', 1.25, delta_width=1)
        self.assertEqual(check_slider(reply, FILL, self.root)['region'], [146, 199, 189, 2])
        self.assertFalse(list(self.root.iterdir()))

    def test_tolerance_mask_and_alpha_failure_crop(self):
        reply = alter(capture(), 152, 159, (104, 215, 196, 253))
        for x, y in [(136, 160), (161, 160), (175, 160), (263, 160), (150, 158), (115, 160)]:
            reply = alter(reply, x, y, (1, 1, 1, 0))
        self.assertFalse(check_slider(reply, FILL, self.root)['mismatched'])
        self.assertFalse(list(self.root.iterdir()))
        for x in (120, 168, 232):
            reply = alter(reply, x, 160, (0, 0, 0, 255))
        reply = alter(reply, 152, 160, (*FILL, 252))
        self.assertEqual(check_slider(reply, FILL, self.root)['mismatched'], 4)

        def last_row(name):
            png = (self.root / (name + '.png')).read_bytes()
            self.assertEqual(unpack('>II', png[16:24]), (152, 2))
            self.assertIn(b'gAMA', png)
            data = zlib.decompress(png.split(b'IDAT', 1)[1])
            self.assertEqual(len(data), 2 * 609)
            return data[-608:]

        self.assertEqual(last_row('expected')[16:20], bytes((20, 26, 40, 255)))
        self.assertEqual(last_row('actual')[144:148], bytes((*FILL, 252)))
        diff = last_row('diff')
        self.assertEqual(diff[144:148], bytes((255, 0, 255, 255)))
        self.assertEqual(diff[80:84], bytes((128, 128, 128, 255)))
        self.assertEqual(diff[:4], bytes((0, 0, 0, 255)))

    def test_srgb_wrong_fill_only_and_exclusive_creation(self):
        reply = capture('srgb')
        self.assertEqual(check_slider(reply, (255, 0, 0), self.root)['mismatched'], 46)
        evidence = {p: p.read_bytes() for p in self.root.iterdir()}
        self.assertEqual(len(evidence), 3)
        self.assertTrue(all(b'sRGB' in data for data in evidence.values()))
        with self.assertRaises(FileExistsError):
            check_slider(reply, (0, 0, 0), self.root)
        self.assertEqual(evidence, {p: p.read_bytes() for p in self.root.iterdir()})

    def test_reject_outside_scene_and_other_controls_without_export(self):
        reply = capture()
        editor = {'children': 'demo/slider:slider,demo/value:number', 'demo/value': '270,148,32,24'}
        for extra in [editor, {'children': '-'}, {'children': 'demo/value:slider'}, {'demo/value': 'private'},
                      {'focused': '1'}, {'editing': '1'}, {'percent': '75'}, {'root': '1'}, {'viewport': '401,240'},
                      {'demo/controls': '135,148,128,24'}, {'demo/slider': '136,228,128,24'}, {'encoding': 'private'},
                      {'demo/bar': '150,96,100,19'}, {'dpi': '1.5'}, {'frame': '0'}, {'demo/slider': 'private'}]:
            with self.subTest(extra=extra), self.assertRaisesRegex(ValueError, '^(?!.*private)'):
                check_slider(replace(reply, fields=reply.fields | extra), FILL, self.root)
        for invalid in [replace(reply, status='denied'), replace(reply, pixels=reply.pixels[:-1]), capture(dpi=.5)]:
            with self.assertRaises(ValueError):
                check_slider(invalid, FILL, self.root)
        for color in [(0, 0), (0, 0, 256), (True, 0, 0), [1, 2, 3]]:
            with self.assertRaises(ValueError):
                check_slider(reply, color, self.root)
        self.assertFalse(list(self.root.iterdir()))


if __name__ == '__main__':
    unittest.main()
