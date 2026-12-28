"""The reference is a separately parsed input, not a native size oracle."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, protocol, reference


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class SolidDiagrams(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(cls.folder, names)

    def case(self, name):
        cases = reference.collect(self.folder / name, self.rows[name])
        self.assertEqual(len(cases), 1, name)
        return cases[0]

    def test_all_growth_and_shrinkage_pairs_read_the_external_xhtml(self):
        for prop, first in (("grow", 2), ("shrink", 1)):
            for number in range(first, 9):
                name = f"flex-{prop}-{number:03}.html"
                with self.subTest(name=name):
                    case = self.case(name)
                    self.assertEqual(case["expected"], [[0, 0, 100, 100, 0x008000]])
                    self.assertNotIn("expected", case["boxes"][0])

    def test_native_values_keep_source_order_decimal_constraints_and_invalid_css(self):
        items = self.case("flex-grow-003.html")["boxes"][0]["children"]
        self.assertEqual([item["style"] for item in items], ["flex-grow: -2;", "flex-grow: -3;"])
        rows = self.case("flex-grow-007.html")["boxes"]
        self.assertEqual([box["width"] for box in rows], [190, 190])
        self.assertNotIn("height", rows[0])
        self.assertEqual(rows[1]["children"][1]["style"], "flex-grow: 0.05;")
        frozen = self.case("flex-grow-008.html")["boxes"][0]["children"][0]
        self.assertEqual(frozen["max_width"], 0)
        shrink = self.case("flex-shrink-006.html")
        self.assertEqual(shrink["boxes"][0]["children"][1]["style"], "flex-shrink: 3;")
        self.assertEqual(shrink["layers"][0]["colors"][2], 0x000000)

    def test_every_container_and_overflow_pixel_matters(self):
        case = self.case("flex-grow-007.html")
        results = [[[0, 0, 190, 50], [0, 0, 100, 50]],
                   [[0, 0, 190, 50], [0, 0, 50, 50], [50, 0, 50, 50]]]
        self.assertEqual(reference.compare(case, results)["status"], "passed")
        self.assertEqual(reference.compare(case, results[:1])["status"], "failed")
        results[-1][-1][2] += 1
        diff = reference.compare(case, results)
        self.assertEqual(diff["status"], "failed")
        self.assertEqual(diff["differing_pixels"], 50)
        self.assertEqual(diff["first_difference"], [100, 50])

    def test_changed_reference_and_exposed_red_each_fail_independently(self):
        case = self.case("flex-shrink-001.html")
        results = [[[0, 0, 100, 100], [0, 0, 60, 100], [60, 0, 40, 100]]]
        self.assertEqual(reference.compare(case, results)["status"], "passed")
        changed = deepcopy(case)
        changed["expected"][0][2] -= 1
        self.assertEqual(protocol.requests(changed), protocol.requests(case))
        self.assertEqual(reference.compare(changed, results)["differing_pixels"], 100)
        results[0][2][0] += 1
        results[0][2][2] -= 1
        self.assertEqual(reference.compare(case, results)["differing_pixels"], 100)

    def test_unsupported_nested_item_or_external_stylesheet_is_not_a_pass(self):
        for name in ("align-items-009.html", "column-flex-child-with-max-width.html", "order-painting.html"):
            self.assertFalse(reference.collect(self.folder / name, self.rows[name]))

    def test_float_reference_border_and_percentage_height(self):
        case = self.case("flex-grow-001.xht")
        self.assertEqual(case["boxes"][0]["children"][2]["height_percent"], 100)
        result = [[[0, 0, 242, 62], [1, 1, 30, 60], [31, 1, 80, 60], [111, 1, 130, 60]]]
        self.assertEqual(reference.compare(case, result)["status"], "passed")
        result[0][0][3] += 1
        self.assertEqual(reference.compare(case, result)["status"], "failed")
        overflow = self.case("flexbox-flex-wrap-nowrap.htm")
        self.assertEqual(overflow["boxes"][0]["border_right"], 60)
        result = [[[0, 0, 120, 120], [0, 0, 60, 120], [60, 0, 60, 120]]]
        self.assertEqual(reference.compare(overflow, result)["status"], "passed")
        result[0][2][2] -= 1
        self.assertEqual(reference.compare(overflow, result)["differing_pixels"], 120)

    def test_order_is_geometry_only_and_rejects_overlapping_items(self):
        case = self.case("flex-order.html")
        result = [[[0, 0, 784, 100], [0, 0, 100, 100], [200, 0, 100, 100], [100, 0, 100, 100]]]
        self.assertEqual(reference.compare(case, result)["status"], "passed")
        result[0][2][0] = 199
        self.assertIn("overlap", reference.compare(case, result)["reason"])

    def test_repeating_bands_and_per_reference_fuzzy_limits(self):
        case = self.case("align-content-004.htm")
        row = [[0, 0, 300, 100], *[[x, y, 150, 21] for y in (0, 39.5, 79) for x in (0, 150)]]
        self.assertEqual(reference.compare(case, [row])["differing_pixels"], 0)
        row[3][1] += 1
        self.assertEqual(reference.compare(case, [row])["status"], "failed")
        case = self.case("justify-content-001.htm")
        result = [[[0, 0, 300, 100], [74, 0, 76, 100], [150, 0, 76, 100]]]
        self.assertEqual(reference.compare(case, result)["status"], "passed")
        case["layers"][0]["colors"][1] -= 1
        self.assertEqual(reference.compare(case, result)["status"], "passed")
        case["fuzzy"][1][1] -= 1
        self.assertEqual(reference.compare(case, result)["status"], "failed")

    def test_inline_sibling_strip_is_also_compared(self):
        case = self.case("flex-003.htm")
        result = [[[0, 0, 300, 50], [0, 0, 150, 50], [150, 0, 150, 50]]]
        self.assertEqual(reference.compare(case, result)["status"], "passed")
        case["layers"][1]["strip"][0][2] -= 1
        self.assertEqual(reference.compare(case, result)["differing_pixels"], 50)

    def test_inline_block_fallback_preserves_min_width_and_flexing_after_wrap(self):
        case = self.case("flexbox-flex-wrap-flexing.html")
        item = case["boxes"][0]["children"][0]
        self.assertEqual((item["min_width"], item["style"]), (100, "flex: 1;"))
        result = [[[0, 0, 150, 100], [0, 0, 150, 50], [0, 50, 150, 50]]]
        self.assertEqual(reference.compare(case, result)["status"], "passed")
        result[0][-1][2] = 100
        self.assertEqual(reference.compare(case, result)["differing_pixels"], 2500)


if __name__ == "__main__":
    unittest.main()
