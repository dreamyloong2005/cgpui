"""Replaced elements, text anchors and independently rounded physical edges."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, protocol, reference, reference_labels, reference_replaced


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class ReplacedTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)

        def css(fixtures, _browser):
            fixtures[0]["nodes"][0]["default_family"] = "Example"
            return [[{"padding-left": "16px"}]]

        cls.cases = {}
        with patch.object(reference_labels, "computed_styles", side_effect=css):
            for name, row in rows.items():
                if reference_replaced.TARGET.fullmatch(name):
                    cls.cases[name], = reference.collect(folder / name, row, object())

    def test_default_canvas_intrinsic_size_and_png_header_do_not_come_from_control(self):
        self.assertEqual(len(self.cases), 14)
        for name, case in self.cases.items():
            self.assertEqual(len(case["boxes"]), 7)
            item = case["boxes"][0]["children"][0]
            if "textarea" in name or "fieldset" in name:
                self.assertNotIn("image_width", item)
                self.assertEqual(item["min_height" if "vert" in name else "min_width"], 0)
            else:
                expected = (16, 16) if "img" in name else (300, 150)
                self.assertEqual((item["image_width"], item["image_height"]), expected)
            self.assertEqual("writing-mode:vertical-lr" in item["style"], name.endswith("v.xhtml"))
            changed = deepcopy(case)
            changed["expected"] = []
            self.assertEqual(protocol.requests(changed), protocol.requests(case))

    def test_anonymous_text_is_not_merged_and_right_float_stays_right(self):
        case = self.cases["flexbox-basic-img-horiz-001.xhtml"]
        text, image = case["boxes"][1]["children"]
        self.assertEqual(text["line_height"], 8)
        self.assertEqual(text["text_char_0"], ord("s"))
        self.assertNotIn("text_char_0", image)
        result = deepcopy(case["expected"])
        result[1][1] = [0, 0, 75, 22]
        self.assertEqual(reference.compare(case, result)["status"], "passed")
        result[1][2][0] -= 1
        self.assertEqual(reference.compare(case, result)["status"], "failed")

    def test_round_shared_edges_not_flexible_lengths(self):
        case = self.cases["flexbox-basic-canvas-vert-001.xhtml"]
        self.assertEqual(case["expected"][2][1:], [[0, 0, 22, 110.8], [0, 110.8, 22, 89.1]])
        result = deepcopy(case["expected"])
        result[1][1] = [0, 0, 22, 9]
        shared = 2 + 196 * 5 / 9
        result[2][1:] = [[0, 0, 22, shared], [0, shared, 22, 200 - shared]]
        self.assertEqual(reference.compare(case, result)["status"], "passed")
        result[2][1][3] = 110.49
        self.assertEqual(reference.compare(case, result)["status"], "failed")


if __name__ == "__main__":
    unittest.main()
