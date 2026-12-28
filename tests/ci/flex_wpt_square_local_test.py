"""Negative controls for local references, gradient sampling and retained image loading."""
import base64
from pathlib import Path
import struct
import sys
import unittest
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import protocol, square, square_boxes, square_image_load, square_raster
from flex_wpt_support.reference_pixels import compare_ink


def bitmap(alpha):
    def pack(tag, body):
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag+body))
    header = struct.pack(">IIBBBBB", 7, 3, 8, 6, 0, 0, 0)
    row = b"\0" + bytes((1, 2, 3, alpha))*7
    data = pack(b"IHDR", header) + pack(b"IDAT", zlib.compress(row*3)) + pack(b"IEND", b"")
    return base64.b64encode(b"\x89PNG\r\n\x1a\n" + data).decode()


class Local(unittest.TestCase):
    def test_requires_corresponding_local_control(self):
        url = "/css/css-flexbox/negative-margins-001.html"
        ref = "/css/css-flexbox/reference/negative-margins-001-ref.html"
        row = dict(type="reftest", urls=[url], references=[[ref, "=="]])
        self.assertTrue(square.supports(row))
        for link in [[ref, "!="], [url, "=="], [ref.replace("001", "002"), "=="]]:
            self.assertFalse(square.supports(dict(row, references=[link])))

    def test_gradient_exposes_one_missing_pixel(self):
        rgb = "linear-gradient(rgb(0, 128, 0) 0px, rgb(0, 128, 0) 2px, rgb(255, 0, 0) 3px)"
        a = dict(gradient=square_raster.gradient(rgb, square_boxes.color), edges={})
        b = dict(fill=0x8000, edges={}, parent=0)
        ref = dict(expected=[[0, 0, 7, 3, 0x8000]])
        for width, delta in [(7, 0), (6, 1)]:
            ink = square_raster.draw([[0, 0, 7, 3], [0, 2, width, 1]], [a, b], 0, 0)
            self.assertEqual(compare_ink(ref, ink)["differing_pixels"], delta)
        with self.assertRaises(ValueError):
            square_raster.draw([[0, 0, 7, 4]], [a], 0, 0)

    def test_absolute_percentages_do_not_use_the_control(self):
        wrapper = [{}, dict({"margin-"+k: "0px" for k in ("top", "bottom", "left", "right")},
                            position="relative", height="312px")]
        css = [dict(display="flex", height="100%", position="absolute", wrapper=wrapper)]
        source = dict(nodes=[dict(tag="div", text="", parent=-1, attrs={})])
        boxes, layers = square_boxes.build(0, source, css, {})
        self.assertEqual(boxes[0]["available_height"], 312)
        self.assertTrue(boxes[0]["shrink_to_fit"])
        self.assertNotIn("height", boxes[0])
        case = dict(kind="square", boxes=boxes, layers=layers, expected=[])
        self.assertEqual(protocol.requests(case), protocol.requests(dict(case, expected=[[0, 0, 5, 7, 1]])))

    def test_load_and_flush_are_both_required(self):
        nodes = [dict(tag="img", attrs={"id": "photo"}, image=dict(pending_image=True))]
        js = """var x = document.getElementById('photo');
            x.onload = function() {document.documentElement.classList.remove('reftest-wait');};
            document.body.offsetHeight;
            x.src = 'data:image/png;base64,""" + bitmap(0) + "';"
        first, after = square_image_load.stages(js, nodes)
        self.assertEqual(after[0]["image_source"], "loaded-png")
        self.assertNotIn("image_source", first[0])
        self.assertEqual(first[0]["image"], dict(pending_image=True))
        self.assertEqual(after[0]["image"], dict(image_width=7, image_height=3))
        for bad in [js.replace("offsetHeight", "title"), js.replace("onload", "onerror"),
                    js.replace(bitmap(0), bitmap(1)), js+"extra();"]:
            with self.assertRaises(ValueError):
                square_image_load.stages(bad, nodes)
