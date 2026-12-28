"""Collapsed-item geometry is evaluated against explicit reference struts."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, panel_surface, protocol, reference


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class StrutTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        cls.cases = {}
        for i in (1, 2, 3):
            name = f"flexbox-collapsed-item-horiz-{i:03}.html"
            cls.cases[i], = reference.collect(folder / name, rows[name])

    def test_strut_is_not_an_input_even_for_the_only_child(self):
        case = self.cases[1]
        self.assertEqual(len(case["boxes"]), 7)
        first = case["boxes"][0]["children"][0]
        self.assertEqual(first["width"], 20)
        self.assertIn("visibility:collapse", first["style"])
        self.assertEqual(case["expected"][0], [[0, 0, 2, 42], [None, None, 0, 0]])
        self.assertEqual(case["expected"][3][-1], [1, 1, 20, 40])
        changed = deepcopy(case)
        changed["expected"] = []
        self.assertEqual(protocol.requests(changed), protocol.requests(case))

    def test_multirow_struts_use_the_prior_lines_height_including_neighboring_items(self):
        case = self.cases[2]
        self.assertEqual(len(case["boxes"]), 7)
        self.assertEqual(case["expected"][0][-1], [1, 26, 30, 20])
        self.assertEqual(case["expected"][-1][-1], [1, 41, 15, 40])
        self.assertEqual(case["boxes"][-1]["children"][2]["height"], 25)

    def test_initial_align_content_stretch_precedes_collapse(self):
        case = self.cases[3]
        self.assertNotIn("height", case["boxes"][0]["children"][1])
        results = [[[0, 0, 27, 62], [1, 1, 25, 10], [0, 0, 0, 0], [1, 41, 10, 30]]]
        self.assertEqual(reference.compare(case, results)["status"], "passed")
        results[0][-1][1] = 31
        self.assertEqual(reference.compare(case, results)["max_difference"], 10)
        results[0][-1][1] = 41
        results[0][2][2] = 10
        self.assertEqual(reference.compare(case, results)["status"], "failed")

    def test_float_rows_advance_by_outer_boxes_and_clear_to_the_lowest_bottom(self):
        case = self.cases[2]
        frames = deepcopy(case["expected"])
        self.assertEqual(list(panel_surface.origins(case, frames)), [
            (13, 13), (55, 13), (13, 70), (55, 70), (97, 70), (13, 127), (55, 127)])
        frames[1][0][3] += 5
        self.assertEqual(list(panel_surface.origins(case, frames))[2], (13, 75))

    def test_strut_and_control_paint_are_not_a_native_input(self):
        for case, count in zip(self.cases.values(), [7, 7, 1], strict=True):
            lines = protocol.requests(case)
            self.assertEqual(len(lines), count)
            self.assertTrue(all(line.startswith("panel strips ") for line in lines))
            change = deepcopy(case)
            del change["expected"]
            change["strip_controls"][0][0][1] = ("red", {})
            self.assertEqual(protocol.requests(change), lines)
        self.assertEqual(len(self.cases[1]["strip_controls"][0]), 1)


if __name__ == "__main__":
    unittest.main()
