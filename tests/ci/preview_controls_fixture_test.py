"""Malformed CG1 receipts should not echo untrusted fields in diagnostics."""
import unittest

from preview_client_fixture_test import FRAME, PAIR, read
from preview_slider_probe import sample_slider


class PreviewControlsTests(unittest.TestCase):
    def test_authorized_dynamic_slider_pixels(self):
        for encoding, colors in [
                ('linear', [(20, 26, 40), (102, 217, 196), (237, 242, 255), (62, 77, 99)]),
                ('srgb', [(79, 90, 110), (170, 238, 227), (247, 249, 255), (135, 149, 167)])]:
            fields = FRAME.replace('100,148,200', '136,148,128') + (
                ' demo/controls=136,148,128,24 editing=0 children=demo/slider:slider'
                ' width=500 height=300 encoding=' + encoding)
            pixels = bytearray(500 * 300 * 4)
            offsets = [4 * (200 * 500 + int(x * 1.25)) for x in (120, 152, 168, 232)]
            for pos, color in zip(offsets, colors):
                pixels[pos:pos+4] = bytes((*color, 255))
            reply = read('capture', fields, bytes(pixels), True)
            self.assertEqual(sample_slider(reply)['rgba'], [list(c) + [255] for c in colors])
            for pos in offsets:
                bad = pixels.copy()
                bad[pos+3] = 0
                with self.assertRaises(ValueError):
                    sample_slider(read('capture', fields, bytes(bad), True))
            with self.assertRaises(ValueError):
                sample_slider(read('capture', fields.replace('136,148,128', '100,148,200'), bytes(pixels), True))

    def test_no_input_in_numeric_errors(self):
        for value in ('90,148', '1.25', '400,240'):
            with self.subTest(value=value), self.assertRaisesRegex(ValueError, '^Invalid geometry$'):
                read('tree', PAIR.replace(value, 'privateInput'))

    def test_slider_required_for_actions(self):
        for frame in (FRAME, PAIR):
            with self.assertRaises(ValueError):
                read('act', frame)
            self.assertEqual(read('act', frame.replace('focused=0', 'focused=1')).status, 'ok')
