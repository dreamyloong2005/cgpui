"""Observed gradients must include hidden spans and the original clipping."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import evaluate, protocol, reference_evidence, square_paint


def scene(gradient, nested=True):
    colored = dict(fill=None, edges={}, gradient=gradient)
    ink = [dict(fill=None, edges={}, clip=True), dict(colored, parent=0)] if nested else [colored]
    box = dict(width=10, height=10)
    if nested:
        box["children"] = [dict(width=10, height=20)]
    layer = dict(index=0, offset=[0, 0, 0, 0], ink=ink, level=[0, False], floating=False, absolute=False)
    case = dict(kind="square", boxes=[box], layers=[layer], expected=[[0, 0, 10, 10, 32768]])
    square_paint.prepare(case)
    return case


class SquareGradient(unittest.TestCase):
    def test_actual_clipping_and_preclip_bands(self):
        case = scene([255, 32768, .5])
        query, = protocol.requests(case)
        self.assertIn(" bands 1 percent ", query)
        self.assertEqual([query], protocol.requests(dict(case, expected=[])))
        raw = ("0 0 0 10 10 0 -10 10 20|10 10 2 "
               "0 -10 10 10 255 1 0 0 10 10 0 0 10 10 32768 1 0 0 10 10")
        good = evaluate.compare(case, [("ok", raw)])
        self.assertEqual((good["status"], good["layout_ink"]["status"]), ("passed", "passed"))
        self.assertEqual(len(good["host_bands"]), 2)
        record = dict(case, **good)
        self.assertEqual(reference_evidence._method(record), "native-paint")
        for fields in (dict(layout_ink={}), dict(host_bands=[]), dict(host_bands=[{}]),
                       dict(host_bands=None), dict(draws=[None, None]), dict(draws=[])):
            self.assertEqual(reference_evidence._method(dict(record, **fields)), "non-pixel")
        for change in (raw.replace("-10 10 10 255", "-10 10 9 255"),
                       raw.replace("1 0 0 10 10", "0", 1), raw.replace("32768", "255")):
            with self.assertRaises(ValueError):
                evaluate.compare(case, [("ok", change)])

    def test_one_pixel_midpoint_requires_original_stops(self):
        gradient = dict(stops=[[0, 32768], [2, 32768], [3, 16711680], [10, 16711680]])
        case = scene(gradient, nested=False)
        self.assertIn(" bands 0 transitions ", protocol.requests(case)[0])
        raw = "0 0 0 10 10|10 10 3 0 0 10 2 32768 0 0 2 10 1 8404992 0 0 3 10 7 16711680 0"
        result = evaluate.compare(case, [("ok", raw)])
        self.assertEqual((result["status"], result["differing_pixels"]), ("failed", 80))
        self.assertEqual(result["layout_ink"]["differing_pixels"], 80)
        with self.assertRaises(ValueError):
            evaluate.compare(case, [("ok", raw.replace("8404992", "8404991"))])
        gradient["stops"][2][0] = 4
        with self.assertRaises(ValueError):
            protocol.requests(case)

    def test_word_overflow_cannot_be_omitted_even_when_same_color(self):
        case = scene([32768, 255, .5], nested=False)
        box = dict(width=10, line_height=10, space_width=10, word_0=20, min_content=20, max_content=20)
        case["boxes"][0]["children"] = [box]
        word = dict(fill=32768, edges={}, parent=0, word=[20, 10], word_label="d3")
        case["layers"][0]["ink"].append(word)
        case["expected"][0][2] = 20
        self.assertIn("glyph_g 128", protocol.requests(case)[0])
        self.assertNotIn("glyph_g", box)
        raw = ("0 0 0 10 10 0 0 10 10|10 10 4 0 0 10 5 32768 0 0 5 10 5 255 0 "
               "0 0 10 10 32768 0 0 0 20 10 32768 0")
        self.assertEqual(evaluate.compare(case, [("ok", raw)])["status"], "passed")
        with self.assertRaises(ValueError):
            evaluate.compare(case, [("ok", raw.replace("20 10", "10 10"))])
        word["word_label"] = "p3"
        with self.assertRaises(ValueError):
            protocol.requests(case)
