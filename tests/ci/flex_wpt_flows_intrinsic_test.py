"""Intrinsic control matrices and replaced element defaults."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, flows, inventory, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Intrinsic(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(cls.folder, names)

    def case(self, name):
        with patch.object(flows, "defaults", return_value=("Times New Roman", 16)):
            case, = flows.collect(self.folder / name, self.rows[name])
            self.assertEqual(case["kind"], "flows")
            return case

    def test_both_48_cell_matrices_keep_all_source_constraints(self):
        for mode, basis in (("min", 20), ("max", 60)):
            case = self.case(f"flex-container-{mode}-content-001.html")
            self.assertEqual(len(protocol.requests(case)), 48)
            for i, box in enumerate(case["boxes"]):
                self.assertTrue(box[f"width_{mode}_content"] and box[f"height_{mode}_content"])
                self.assertFalse({"width", "height"} & box.keys())
                child, = box["children"]
                self.assertEqual(child["border_left"], 2)
                self.assertEqual(child["padding_right"], 3)
                self.assertEqual(child["margin_bottom"], 5)
                self.assertEqual(child["max_content"], 30 if i < 24 else 10)
            self.assertEqual(case["boxes"][3]["children"][0]["style"], f"flex:{basis}px")

    def test_read_control_dimensions_without_adjusting_for_native_auto_minima(self):
        case = self.case("flex-container-min-content-001.html")
        frames = deepcopy(case["expected"])
        self.assertEqual(frames[0], [[0, 0, 30, 40], [5, 5, 20, 30]])
        self.assertEqual(frames[12], [[0, 0, 22, 40], [5, 5, 12, 30]])
        self.assertEqual(flows.compare(case, frames)["status"], "passed")
        frames[12][1][2] = 20
        frames[35][1][3] += 1
        verdict = flows.compare(case, frames)
        self.assertEqual(verdict["status"], "failed")
        self.assertEqual(verdict["mismatched_cells"], [12, 35])
        self.assertEqual(flows.compare(case, frames[:-1])["status"], "failed")

    def test_empty_svg_uses_css_default_object_size_without_transferred_ratio(self):
        case = self.case("flex-svg-no-intrinsic-column-001.html")
        child, = case["boxes"][0]["children"]
        self.assertEqual((child["image_width"], child["image_height"]), (300, 150))
        self.assertTrue(child["svg_no_ratio"])
        self.assertNotIn("ratio", child)
        frames = [[0, 0, 150, 0], [0, 0, 150, 150]]
        self.assertEqual(flows.compare(case, [frames])["status"], "passed")
        frames[1][3] = 75
        self.assertEqual(flows.compare(case, [frames])["differing_pixels"], 11250)

    def test_percentage_flex_basis_uses_the_stretched_height_not_a_probe_size(self):
        case = self.case("flex-basis-011.html")
        row, a, b = case["boxes"]
        column, = row["children"]
        self.assertEqual(column["style"], "flex-direction:column")
        self.assertTrue(a["measure_text"] and b["measure_text"])
        for item in column["children"]:
            self.assertEqual(item["style"], "flex:1 0 100%")
            self.assertFalse(item.keys() & {"height", "height_percent", "width"})
        frames = [[0, 0, 784, 40], [0, 0, 37, 40], [0, 0, 37, 42],
                  [1, 1, 32, 18], [0, 42, 37, 42], [1, 43, 35, 18]]
        runs = [[[0, 0, 32, 18]], [[0, 0, 35, 18]]]
        self.assertEqual(flows.compare(case, [frames, *runs])["status"], "passed")
        frames[4][1] = 20
        self.assertEqual(flows.compare(case, [frames, *runs])["max_difference"], 22)

    def test_inner_symbol_does_not_supply_the_outer_svg_viewbox(self):
        case = self.case("flex-item-aspect-ratio-svg-use-symbol-001.html")
        row, label = case["boxes"]
        icon, = row["children"][0]["children"]
        image, = icon["children"]
        self.assertNotIn("width", icon)
        self.assertTrue(image["svg_no_ratio"] and label["measure_text"])
        self.assertEqual((image["width_percent"], image["height_percent"]), (100, 100))
        frames = [[0, 0, 302, 24], [116, 1, 20, 22], [116, 1, 20, 20],
                  [116, 1, 20, 20], [136, 1, 50, 22]]
        results = [frames, [[0, 0, 50, 22]]]
        self.assertEqual(flows.compare(case, results)["status"], "passed")
        frames[3][2] = 300
        self.assertEqual(flows.compare(case, results)["mismatched_panels"], [0])

    def test_svg_variations_and_the_forced_relayout_are_all_preserved(self):
        case = self.case("flex-item-aspect-ratio-svg-use-symbol-002.html")
        boxes = case["boxes"]
        self.assertEqual(len(boxes), 9)
        self.assertEqual(len(protocol.requests(case)), 9)
        self.assertEqual([p["width"] for p in case["expected"]], [20, 20, 40, 10, 20, 20, 20, 30])
        self.assertNotIn("available_width", boxes[4])
        self.assertEqual(boxes[5]["available_width"], 0)
        self.assertTrue(boxes[6]["children"][0]["children"][0]["children"][0]["svg_ratio_only"])
        self.assertEqual(boxes[7]["children"][0]["children"][0]["height"], 30)
        self.assertEqual(case["before"][7]["children"][0]["children"][0]["height"], 20)


if __name__ == "__main__":
    unittest.main()
