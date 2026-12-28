"""Independent scroll references, physical gutters and dynamic state transitions."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, flow_scroll, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "needs pinned Flexbox sources")
class ScrollControls(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.subjects = {}
        for name, row in inventory.inventory(folder, names).items():
            if cases := flow_scroll.collect(folder / name, row):
                cls.subjects[Path(name).stem] = cases

    def test_all_checks_use_native_queries_without_reference_data(self):
        self.assertEqual(len(self.subjects), 18)
        for cases in self.subjects.values():
            self.assertEqual(cases[0]["kind"], "flows")
            self.assertTrue(all(c["kind"] == "scroll" for c in cases[1:]))
            for case in cases:
                original = protocol.requests(case)
                self.assertTrue(original)
                self.assertEqual(original, protocol.requests(dict(case, expected=[])))

    def test_cross_line_uses_classic_scrollbar_inside_border_box(self):
        for i in (1, 2):
            case, *checks = self.subjects[f"layout-algorithm_algo-cross-line-00{i}"]
            box, = case["boxes"]
            self.assertEqual(box["children"][0]["gutter_y"], 15)
            self.assertEqual(len(checks), 2)
            frames = deepcopy(case["expected"])
            self.assertEqual(flow_scroll.compare(case, frames)["status"], "passed")
            frames[0][1][2] += 1
            self.assertEqual(flow_scroll.compare(case, frames)["status"], "failed")

    def test_asymmetric_insets_preserve_percent_input(self):
        case, *checks = self.subjects["percentage-size-subitems-001"]
        self.assertEqual(len(checks), 9)
        for box in case["boxes"]:
            item, = box["children"]
            leaf, = item["children"]
            self.assertNotIn("width", item)
            self.assertEqual((leaf["width_percent"], leaf["height_percent"]), (100, 100))
        self.assertEqual(case["expected"][0][-1], [32, 23, 82, 48])

    def test_wrapping_contents_and_auto_height(self):
        case = self.subjects["content-height-with-scrollbars"][0]
        self.assertEqual(case["expected"][3], [[0, 0, 784, 85], [10, 10, 300, 50], [310, 10, 300, 50]])
        host = case["boxes"][3]
        self.assertNotIn("height", host)
        self.assertEqual(host["max_height"], 100)

    def test_after_layout_scripts_keep_original_live_tree(self):
        zero, check = self.subjects["overflow-auto-001"]
        self.assertNotIn("width", zero["before"][1]["children"][0])
        self.assertEqual(zero["boxes"][1]["children"][0]["width"], 0)
        self.assertTrue(protocol.requests(zero)[1].startswith("relayout "))
        reveal, check = self.subjects["position-absolute-scrollbar-freeze"]
        self.assertEqual(len(reveal["before"][0]["children"]), 1)
        self.assertEqual(len(reveal["boxes"][0]["children"]), 2)
        self.assertEqual(check["indices"], [3])

    def test_clipped_panel_compares_labels_beyond_first_screen(self):
        case = self.subjects["flex-child-percent-basis-resize-1"][0]
        labels = [[0, 18 * i, 10, 18] for i in range(len(case["labels"]))]
        results = [[case["expected"]] * 4 + deepcopy(labels), [case["expected"]] * 2 + labels]
        self.assertEqual(flow_scroll.compare(case, results)["status"], "passed")
        results[0][-1][1] -= 1
        self.assertEqual(flow_scroll.compare(case, results)["status"], "failed")

    def test_8_physical_scrollbar_strips_cover_the_backing(self):
        case = self.subjects["cross-axis-scrollbar"][0]
        self.assertEqual(len(case["boxes"]), 8)
        self.assertEqual(case["expected"][:2], [[100, 75], [125, 50]])
        self.assertEqual(case["expected"][5:7], [[100, 50], [100, 50]])


if __name__ == "__main__":
    unittest.main()
