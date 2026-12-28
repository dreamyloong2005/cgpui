"""Observable image fills, upright glyph masks and independent reference planes."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, flow_figure, flow_figure_digits, inventory, protocol


class UprightDigits(unittest.TestCase):
    @staticmethod
    def glyphs():
        chars = "０１２３４５６７８９"

        def glyph(digit, x, y, rgb):
            return f"G {chars[digit].encode().hex()} 1 {x} {y} 1 1 {rgb} {digit+1:02x}"
        probes = [glyph(i, 0, 0, "0 0 0") for i in range(10)]
        text = [glyph(i+1, x, i*16, "255 255 255") for x in (32, 16) for i in range(3)]
        return "16 16 6 " + " ".join(text) + " 10 " + " ".join(probes)

    def test_fullwidth_upright_probe_translation(self):
        case = dict(labels=[[]], reference_labels=[["１２３\0１２３", "white", "vertical-rl", [0, 0, 48, 48, 0]]])
        raw = self.glyphs()
        def compare(data):
            return flow_figure_digits.apply(case, bytearray(800*600*3), bytearray(800*600*3), data)
        original, fixed = compare(raw)
        self.assertEqual(original, fixed)
        for change in (raw.replace("32 0", "31 0", 1), raw.replace("efbc91", "efbc92", 1),
                       raw.replace("255 02", "255 04", 1)):
            self.assertNotEqual(change, raw)
            moved, control = compare(change)
            self.assertNotEqual(moved, control)
        for bad in (raw.replace("16 16 6", "16 16 5"), raw.replace("0 0 0 01", "0 0 0 02"), raw + " 0"):
            with self.assertRaises(ValueError):
                compare(bad)


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "needs pinned figures")
class FigureInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {case["name"]: case for path, row in inventory.inventory(folder, names).items()
                     for case in flow_figure.collect(folder / path, row)}

    def test_controls_never_enter_requests(self):
        self.assertEqual(len(self.cases), 6)
        for case in self.cases.values():
            query, = protocol.requests(case)
            self.assertTrue(query.startswith("panel figure "))
            no_control = dict(case, figure_control=None, expected=None, reference_labels=None, outer=None)
            self.assertEqual(protocol.requests(no_control), [query])

    def test_authenticated_image_identity_crop_and_control(self):
        case = deepcopy(self.cases["flexbox-definite-cross-size-constrained-percentage.html"])
        raw = "0 0 784 50 0 0 784 25 0 0 25 25 | 1 0 0 25 25 I 1 60 60"
        def run(text):
            return evaluate.compare(case, [("ok", text)])
        result = run(raw)
        self.assertEqual(result["status"], "passed")
        image, = result["figure_ink"]["images"]
        self.assertEqual((image["bounds"], image["rgb"]), ([0, 0, 25, 25], 32768))
        for edit in ("25 24 I", "25 25 R", "25 25 I 1"):
            with self.assertRaises(ValueError):
                run(raw.replace("25 25 I", edit))
        for edit in ("I 2 60 60", "I 1 60 61"):
            with self.assertRaises(ValueError):
                run(raw.replace("I 1 60 60", edit))
        case["figure_control"][0]["resource"]["rgb"] = 255
        self.assertEqual(run(raw)["status"], "failed")

    def test_command_recolor_is_not_inferred_from_boxes(self):
        case = deepcopy(self.cases["css-flexbox-row.html"])
        raw = ("0 0 34 94 2 2 30 45 17 2 15 45 2 2 15 45 2 47 30 45 17 47 15 45 2 47 15 45 | "
               "5 0 0 34 94 B 2 0 -1 17 2 15 45 R 16753920 2 2 15 45 R 8421504 "
               "17 47 15 45 R 255 2 47 15 45 R 16776960")
        self.assertEqual(evaluate.compare(case, [("ok", raw)])["status"], "passed")
        case["surface"]["figure"][2]["fill"] = 255
        result = evaluate.compare(case, [("ok", raw.replace("16753920", "255"))])
        self.assertEqual((result["differing_pixels"], result["status"]), (0, "failed"))
        self.assertFalse(result["figure_ink"]["match"])
