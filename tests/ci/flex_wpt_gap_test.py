"""Gap reftests use separate reference documents, never browser layout as input."""
from collections import Counter
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, gap, gap_sections, inventory, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Gap(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        with patch.object(gap_sections, "defaults", return_value=("Times New Roman", 16)):
            for name, row in inventory.inventory(folder, names).items():
                if not name.startswith("gap-"):
                    continue
                path = folder / name
                checks = gap.collect(path, row)
                if row["type"] != "reftest":
                    if checks:
                        raise AssertionError("duplicated support or harness file: " + name)
                    continue
                case, = checks
                cls.cases[path.stem] = case

    def test_complete_inventory_and_disjoint_reference_inputs(self):
        totals = Counter(c.get("comparison", c["kind"]) for c in self.cases.values())
        self.assertEqual(totals, {"margin-control-border-boxes": 31, "caption-relative-solid-rgb": 11})
        for case in self.cases.values():
            altered = deepcopy(case)
            altered["expected"] = None
            self.assertEqual(protocol.requests(case), protocol.requests(altered))
            self.assertEqual(gap.compare(case, [])["status"], "failed")

    def test_rtl_and_vertical_controls_do_not_normalize_away_direction(self):
        case = self.cases["gap-001-rtl"]
        box, = case["boxes"]
        self.assertNotIn("width", box)
        self.assertIn("direction: rtl;", box["style"])
        self.assertIn("gap: 20px;", box["style"])
        self.assertNotIn("margin", str(box))
        frames = [[0, 0, 784, 100], [536, 0, 248, 100], [268, 0, 248, 100], [0, 0, 248, 100]]
        self.assertEqual(gap.compare(case, [frames])["status"], "passed")
        frames[1:] = reversed(frames[1:])
        self.assertEqual(gap.compare(case, [frames])["status"], "failed")
        vertical = self.cases["gap-003-rl"]
        box, = vertical["boxes"]
        self.assertEqual(box["available_height"], 584)
        self.assertEqual(box["children"][0]["width"], 40)
        frames = [[0, 0, 100, 584], [60, 0, 40, 282], [0, 0, 40, 282],
                  [60, 302, 40, 282], [0, 302, 40, 282]]
        self.assertEqual(gap.compare(vertical, [frames])["status"], "passed")
        self.assertEqual(gap.compare(self.cases["gap-003-lr"], [frames])["status"], "failed")

    def test_css_percent_and_calc_gap_not_pre_resolved_in_native_requests(self):
        case = self.cases["gap-009-ltr"]
        box, = case["boxes"]
        self.assertIn("gap: 50% 1rem;", box["style"])
        frames = [[0, 0, 784, 100], [0, 0, 384, 25], [400, 0, 384, 25],
                  [0, 75, 384, 25], [400, 75, 384, 25]]
        self.assertEqual(gap.compare(case, [frames])["status"], "passed")
        frames[3][1] -= 1
        self.assertEqual(gap.compare(case, [frames])["max_error"], 1)
        case = deepcopy(self.cases["gap-010-ltr"])
        box, = case["boxes"]
        self.assertIn("gap: calc(10% - 1rem / 2);", box["style"])
        frames = [[0, 0, 784, 100]] + [[213.6*i, 0, 143.2, 100] for i in range(4)]
        self.assertEqual(gap.compare(case, [frames])["status"], "passed")
        case["expected"]["control"]["children"][2]["style"]["margin-inline-start"] = "60px"
        self.assertEqual(gap.compare(case, [frames])["status"], "failed")

    def test_wrapped_text_reference_uses_standalone_font_measurements(self):
        case = self.cases["gap-007-ltr"]
        box, *runs = case["boxes"]
        self.assertEqual(len(runs), 4)
        for item, run in zip(box["children"], runs, strict=True):
            self.assertEqual(run["line_height"], 18)
            self.assertEqual(run["text_char_0"], item["text_char_0"])
            self.assertTrue(run["measure_text"])
            self.assertFalse(run.keys() & {"width", "height", "style"})
        frames = [[0, 0, 200, 100], [0, 0, 128, 18], [0, 38, 128, 18],
                  [0, 76, 128, 18], [148, 0, 52, 18]]
        labels = [[[0, 0, w, 18]] for w in (92, 107, 39, 31)]
        self.assertEqual(gap.compare(case, [frames, *labels])["status"], "passed")
        labels[1][0][2] += 2
        self.assertEqual(gap.compare(case, [frames, *labels])["max_error"], 1)
        self.assertEqual(gap.compare(case, [frames])["status"], "failed")

    def test_red_backdrop_and_overflow_remain_visible(self):
        case = self.cases["gap-011"]
        self.assertEqual(case["backdrop"], [[0, 0, 100, 100, 0xff0000]])
        frames = [[0, 0, 200, 100], [0, 0, 100, 50], [0, 50, 100, 50]]
        self.assertEqual(gap.compare(case, [frames])["status"], "passed")
        frames[2][0] = 1
        self.assertEqual(gap.compare(case, [frames])["differing_pixels"], 100)
        case = self.cases["gap-013"]
        frames = [[0, 0, 100, 100], [0, 0, 0, 100], [100, 0, 0, 100]]
        self.assertEqual(gap.compare(case, [frames])["status"], "passed")
        frames[1][2] = 1
        self.assertEqual(gap.compare(case, [frames])["differing_pixels"], 100)

    def test_preserves_intrinsic_inline_and_out_of_flow_nodes(self):
        for name, keyword in (("gap-015", "width_min_content"), ("gap-016", "width_max_content")):
            box, = self.cases[name]["boxes"]
            self.assertTrue(box[keyword])
            self.assertNotIn("width", box)
            item = box["children"][0]
            self.assertNotIn("width", item)
            self.assertEqual([n["width"] for n in item["children"] if n["inline_block"]], [10, 10])
        for name in ("gap-020", "gap-021"):
            box, = self.cases[name]["boxes"]
            self.assertEqual(box["min_width"], 100)
            self.assertTrue(box["children"][0]["absolute"])

    def test_nested_percentage_gap_and_generated_boxes_are_not_flattened(self):
        case = self.cases["gap-percentage-wrap"]
        outer, = case["boxes"][0]["children"]
        self.assertIn("gap: 1%;", outer["style"])
        for inner in outer["children"]:
            self.assertTrue(inner["height_fit_content"])
            self.assertTrue(inner["flex"])
            self.assertEqual(inner["children"], [dict(height=50, style="")])
        frames = [[0, 0, 784, 100], [0, 0, 100, 100], [0, 0, 100, 50], [0, 0, 0, 50],
                  [0, 50, 100, 50], [0, 50, 0, 50]]
        self.assertEqual(gap.compare(case, [frames])["status"], "passed")
        for frame in frames[1:]:
            frame[0] += 1
        self.assertEqual(gap.compare(case, [frames])["differing_pixels"], 200)

    def test_collapse_outline_detects_incorrect_intrinsic_width(self):
        case = self.cases["gap-collapse"]
        self.assertEqual(len(case["boxes"]), 6)
        results = []
        for i, box in enumerate(case["boxes"]):
            self.assertEqual("width_max_content" in box, i >= 3)
            positions = iter([0, 100, 200])
            results.append([[0, 0, 250 if i >= 3 else 784, 50]] + [
                [0, 0, 0, 0] if "collapse" in n["style"] else [next(positions), 0, 50, 50]
                for n in box["children"]])
        self.assertEqual(gap.compare(case, results)["status"], "passed")
        results[-1][0][2] = 350
        self.assertEqual(gap.compare(case, results)["status"], "failed")


if __name__ == "__main__":
    unittest.main()
