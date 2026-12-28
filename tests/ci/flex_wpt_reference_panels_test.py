"""Independent margin, paint-order and anonymous-run controls for WPT panels."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, protocol, reference, reference_labels
from flex_wpt_support import reference_gutters, reference_paint_panels, reference_runs, reference_run_controls


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class PanelReferences(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)

        def css(fixtures, _browser):
            fixtures[0]["nodes"][0]["default_family"] = "Example"
            return [[{"padding-left": "16px"}]]

        cls.cases = {}
        with patch.object(reference_labels, "computed_styles", side_effect=css):
            browser = object()
            for name, row in rows.items():
                if any(a.TARGET.fullmatch(name) for a in (reference_gutters, reference_paint_panels, reference_runs)):
                    cls.cases[Path(name).stem.removeprefix("flexbox-")] = reference.collect(folder / name, row, browser)

    def test_native_queries_never_contain_reference_planes_or_track_dimensions(self):
        self.assertEqual(len(self.cases), 16)
        for name, cases in self.cases.items():
            self.assertTrue(cases, name)
            for case in cases:
                altered = dict(deepcopy(case), expected=["bogus"], name="other", reference="other")
                self.assertEqual(protocol.requests(altered), protocol.requests(case), name)

    def test_margin_controls_for_auto_margins_and_vertical_tracks(self):
        case, = self.cases["column-row-gap-001"]
        self.assertEqual(case["expected"][0][1], [3.5, 31, 30, 30])
        self.assertEqual(case["expected"][0][-2], [121, 161, 30, 30])
        case, = self.cases["column-row-gap-002"]
        self.assertEqual(case["expected"][0][-1], [41, 171, 30, 30])
        case, = self.cases["column-row-gap-003"]
        self.assertEqual([group[0][3] for group in case["expected"]], [102, 92])
        self.assertNotIn("height", case["boxes"][0])

    def test_vertical_row_gap_rejects_wrong_wrap(self):
        case, = self.cases["column-row-gap-004"]
        self.assertIn("row-gap:20%", case["boxes"][2]["style"])
        self.assertNotIn("width", case["boxes"][2])
        frames = deepcopy(case["expected"])
        self.assertEqual(frames[2], [[0, 0, 104, 104], [2, 2, 50, 50], [52, 2, 50, 50]])
        frames[2] = frames[0]
        self.assertEqual(reference.compare(case, frames)["status"], "failed")

    def test_float_references_preserve_reversed_groups_and_negative_levels(self):
        self.assertEqual(len(self.cases["paint-ordering-001"][0]["boxes"]), 6)
        case, = self.cases["paint-ordering-002"]
        self.assertEqual(len(case["boxes"]), 19)
        self.assertEqual([case["expected"][4*i][4] for i in (0, 7)], [0xadd8e6, 0xffc0cb])
        self.assertEqual(len(self.cases["items-as-stacking-contexts-001"][0]["boxes"]), 5)
        self.assertIn("order:1", case["boxes"][7]["children"][0]["style"])

    def test_native_grandchildren_must_interleave_by_stacking_level(self):
        from flex_wpt_support import square
        case, = self.cases["items-as-stacking-contexts-003"]
        self.assertTrue(protocol.requests(case)[0].startswith("paint "))
        root, a, b, purple, lime, teal = case["expected"]
        self.assertEqual([purple[4], lime[4], teal[4]], [0x800080, 0x00ff00, 0x008080])
        for final, status in (([lime, teal], "passed"), ([teal, lime], "failed")):
            commands = [root, a, b, purple] + final
            raw = "74 24 6 " + " ".join(" ".join(map(str, command)) + " 0" for command in commands)
            self.assertEqual(square.compare(case, [raw])["status"], status)

    def test_zero_sized_parents_must_not_hide_ink(self):
        from flex_wpt_support import square
        case, = self.cases["paint-ordering-003"]
        raw = "784 0 3 0 0 0 0 16711680 0 0 0 0 0 16711680 0 0 0 {} {} 65280 0"
        for size, status in ((0, "failed"), (100, "passed")):
            self.assertEqual(square.compare(case, [raw.format(size, size)])["status"], status)

    def test_white_space_and_intrinsic_image_sizes(self):
        case, = self.cases["whitespace-handling-001b"]
        self.assertEqual(case["boxes"][2]["children"][0]["image_width"], 16)
        self.assertEqual(reference_run_controls.goal(case["expected"][1], [])[1], [38.5, 1, 30, 100])
        case, = self.cases["whitespace-handling-002"]
        self.assertEqual(len(case["expected"]), 9)
        run = case["boxes"][2]["children"][0]
        self.assertTrue(run["text_anonymous"])
        self.assertTrue(run["text_pre"])
        self.assertEqual("".join(chr(run[f"text_char_{i}"]) for i in range(8)), "  abc   ")

    def test_before_and_after_have_distinct_alignment_and_stable_order(self):
        case, = self.cases["with-pseudo-elements-003"]
        self.assertTrue(case["boxes"][0]["children"][0]["pseudo_row"])
        self.assertTrue(case["boxes"][1]["children"][-1]["pseudo_cell"])
        case, = self.cases["with-pseudo-elements-001"]
        frames = reference_run_controls.goal(case["expected"][0], [(12, 20)] * 4)
        self.assertEqual(frames[1:3], [[0, 15, 12, 20], [96, 30, 12, 20]])
        case, = self.cases["with-pseudo-elements-002"]
        probes = [(12, 20)] * len(case["boxes"])
        positions = [[r[0] for r in reference_run_controls.goal(p, probes)[1:]] for p in case["expected"]]
        self.assertEqual(positions[:2], [[12, 0], [0, 12]])

    def test_whitespace_reaches_the_native_tree(self):
        case, = self.cases["whitespace-handling-001a"]
        self.assertIn("pre_gap_1_1 9", protocol.requests(case)[0])
        self.assertIn("pre_gap_0_0 32", protocol.requests(case)[1])
        self.assertIn("pre_gap_1_0 10", protocol.requests(case)[2])
        case, = self.cases["whitespace-in-flexitem-001"]
        self.assertIn("pre_gap_1_0 32", protocol.requests(case)[1])
        self.assertTrue(case["boxes"][1]["children"][0]["label_bold"])


if __name__ == "__main__":
    unittest.main()
