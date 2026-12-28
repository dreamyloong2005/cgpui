"""Verify automatic minimums and min/max containers against independent controls."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, protocol, reference


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class SizingTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(cls.folder, names)

    def case(self, name):
        case, = reference.collect(self.folder / name, self.rows[name])
        changed = deepcopy(case)
        changed["expected"][0][1][2] += 1
        self.assertEqual(protocol.requests(changed), protocol.requests(case))
        return case

    def test_all_replaced_controls_use_the_actual_png_not_the_reference_size(self):
        for axis in ("width", "height"):
            for suffix in "abc":
                with self.subTest(axis=axis, suffix=suffix):
                    case = self.case(f"flexbox-min-{axis}-auto-002{suffix}.html")
                    self.assertEqual(case["comparison"], "replaced-border-boxes")
                    self.assertEqual(len(case["boxes"]), 3)
                    images = [host["children"][0] for host in case["boxes"]]
                    self.assertEqual(images[0][axis], 100)
                    self.assertEqual(images[1]["style"], "flex-basis:100px")
                    self.assertEqual(images[2]["style"], "flex-basis:10px")
                    for child in images:
                        self.assertEqual([child["image_width"], child["image_height"]], [16, 16])
                    host = [0, 0, 0, 34] if axis == "width" else [0, 0, 34, 1]
                    actual = [[host, [0, 0, 34, 34]] for _ in images]
                    self.assertEqual(reference.compare(case, actual)["status"], "passed")
                    actual[1][1][3] -= 1
                    self.assertEqual(reference.compare(case, actual)["status"], "failed")

    def test_cross_axis_clamping_and_shrink_to_fit_are_not_pre_resolved(self):
        case = self.case("flexbox-min-height-auto-002b.html")
        host = case["boxes"][0]
        self.assertTrue(host["shrink_to_fit"])
        self.assertEqual(host["max_width"], 34)
        self.assertEqual(host["children"][0]["min_width"], 30)
        self.assertNotIn("width", host["children"][0])
        case = self.case("flexbox-min-width-auto-002c.html")
        image = case["boxes"][0]["children"][0]
        self.assertEqual((image["height"], image["max_height"]), (60, 30))

    def test_auto_container_min_wins_over_max_and_invisible_zero_item_is_checked(self):
        horizontal = self.case("flexbox-sizing-horiz-001.xhtml")
        self.assertEqual(len(horizontal["boxes"]), 7)
        self.assertEqual(horizontal["boxes"][0]["available_width"], 784)
        self.assertNotIn("width", horizontal["boxes"][0])
        self.assertEqual(horizontal["expected"][4], [[0, 0, 22, 12], [1, 1, 0, 10],
                                                    [1, 1, 40, 10], [41, 1, 10, 10]])
        self.assertEqual(horizontal["expected"][5][0], [0, 0, 60, 12])
        vertical = self.case("flexbox-sizing-vert-001.xhtml")
        self.assertEqual(len(vertical["boxes"]), 9)
        self.assertEqual(vertical["expected"][0][0], [0, 0, 12, 102])
        self.assertEqual(vertical["expected"][6][1], [1, 1, 10, 0])
        self.assertEqual(vertical["boxes"][-1]["min_height"], 140)
        self.assertEqual(vertical["boxes"][-1]["max_height"], 20)
        actual = deepcopy(vertical["expected"])
        self.assertEqual(reference.compare(vertical, actual)["status"], "passed")
        actual[6][1][3] = 1
        self.assertEqual(reference.compare(vertical, actual)["status"], "failed")


if __name__ == "__main__":
    unittest.main()
