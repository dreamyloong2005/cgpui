"""Relative WPT DOMRect assertions over unrounded CGPUI text layout."""
from copy import deepcopy
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import evaluate, protocol, relayout, relayout_text
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


class TextGuardTest(unittest.TestCase):
    def test_only_reviewed_programs(self):
        for name in (relayout.TEXT_SHRINK, relayout.TEXT_SUBGRIDS, relayout.LANE_SUBGRIDS):
            with self.subTest(name=name), tempfile.TemporaryDirectory() as tmp:
                path = Path(tmp) / name
                path.parent.mkdir(parents=True)
                path.write_text("<script>test(()=>{assert_true(true);});</script>")
                with self.assertRaisesRegex(ValueError, "unreviewed"):
                    relayout.cases(path, name)

    def test_malformed_or_incomplete_sequences_never_pass(self):
        sample = dict(context={}, relations=[["assert_equals", 1, 0], ["assert_equals", 2, 0]])
        for answer in ("", "1 1", "1 1 1 1", "nan nan nan", "inf inf inf",
                       "0 0 0", "-2 -2 -2", "1 invalid 1"):
            with self.subTest(answer=answer), self.assertRaises(ValueError):
                relayout_text.compare_heights(sample, answer)
        for changes in ([], [["assert_equals", 1, 0]], [["assert_equals", 1, 1]] * 2):
            with self.assertRaises(ValueError):
                relayout_text.compare_heights(dict(sample, relations=changes), "1 1 1")

    def test_native_tree_has_no_assertion_or_expected_measurement(self):
        native = (ROOT / "tests/ui/grid_wpt_relayout_text.hpp").read_text(encoding="utf8")
        self.assertIn("make_unique<LabelElement>", native)
        self.assertIn("make_unique<GridElement>", native)
        self.assertIn("max_digits10", native)
        self.assertNotIn("assert_equals", native)
        self.assertNotIn("assert_greater_than", native)
        self.assertNotIn("lround(", native)


@unittest.skipUnless((GRID / relayout.TEXT_SHRINK).exists(), "pinned WPT cache not populated")
class PinnedTextTest(unittest.TestCase):
    def case(self, name):
        case, = relayout.cases(GRID / name, name)
        self.assertEqual((case["kind"], case["property"]), ("relayout", "native-text"))
        self.assertEqual(case["expected"], [])
        encoded = protocol.request(0, case)
        self.assertEqual(encoded, protocol.request(0, dict(case, relations=[])))
        self.assertNotEqual(encoded, protocol.request(0, dict(case, underlying="different")))
        self.assertEqual(evaluate.compare(case, ("error", "1 1 1"), [])["status"], "failed")
        return case

    def test_container_shrink_requires_strict_increase(self):
        case = self.case(relayout.TEXT_SHRINK)
        self.assertEqual(case["phases"], 2)
        box = case["context"]
        self.assertEqual((box["frame_width"], box["new_width"], box["border_top"]), (1000, 250, 2))
        self.assertEqual(case["children"][0]["min_height"], 0)
        self.assertIn("try resizing the window", case["underlying"])
        for values, status in (("64 64", "failed"), ("64 63", "failed"), ("64 64.125", "passed")):
            self.assertEqual(evaluate.compare(case, ("ok", values), [])["status"], status)

    def test_sibling_subgrids_compare_raw_heights_not_pixel_rounding(self):
        case = self.case(relayout.TEXT_SUBGRIDS)
        self.assertEqual((case["phases"], case["targets"]), (1, ["f1", "f2", "f3"]))
        self.assertEqual(case["context"]["width"], 400)
        self.assertIn("gap:16px", case["declarations"])
        labels = case["underlying"].split("\x1e")
        self.assertEqual(labels[::2], ["Top"] * 3)
        self.assertIn("Long text long enough", labels[1])
        self.assertEqual(len(set(labels[1::2])), 1)
        for card in case["children"]:
            self.assertIn("row-gap:0", card["template"])
            self.assertEqual(card["declarations"], "grid-row:span 3")
            heading, inner = card["children"]
            self.assertTrue(heading["heading"])
            self.assertEqual((inner["padding_top"], inner["declarations"]), (16, "grid-row:span 2"))
            self.assertTrue(inner["children"][0]["hidden"])
        changed = deepcopy(case)
        changed["children"][-1]["children"][1]["padding_top"] += 1
        self.assertNotEqual(protocol.request(0, case), protocol.request(0, changed))
        ok = evaluate.compare(case, ("ok", "63.84375 63.84375 63.84375"), [])
        self.assertEqual(ok["status"], "passed")
        bad = evaluate.compare(case, ("ok", "63.84375 63.84375 63.8437805"), [])
        self.assertEqual(bad["status"], "failed")
        self.assertEqual(bad["differences"], [dict(ordinal=1, relation="assert_equals",
                                                  actual=63.8437805, reference=63.84375)])

    def test_lane_siblings_preserve_row_axis_and_two_levels_of_subgrids(self):
        row = self.case(relayout.LANE_SUBGRIDS)
        self.assertEqual(row["context"], dict(grid_profile=1, lane_rows=True, width=400))
        self.assertEqual(row["declarations"],
                         "display:grid-lanes;grid-template-rows:repeat(6, auto);gap:16px")
        self.assertEqual(row["targets"], ["f1", "f2", "f3"])
        self.assertEqual(row["relations"], [["assert_equals", 1, 0], ["assert_equals", 2, 0]])
        self.assertEqual(len(row["underlying"].split("\x1e")), 6)
        self.assertEqual(len(row["children"]), 3)
        for card in row["children"]:
            title, inner = card["children"]
            self.assertTrue(title["heading"])
            for sub in (card, inner):
                self.assertEqual(sub["declarations"], "grid-row:span 2")
                self.assertIn("grid-template-rows:subgrid", sub["template"])
            self.assertIn("row-gap:0", card["template"])
            self.assertEqual((card["border_right"], inner["padding_left"]), (1, 16))
            self.assertEqual(inner["children"], [dict(hidden=True, scrollable_x=True,
                                                      scrollable_y=True, measure_leaf=True)])
        self.assertEqual(evaluate.compare(row, ("ok", "34 34 34"), [])["status"], "passed")
        bad = evaluate.compare(row, ("ok", "34 34.125 32"), [])
        self.assertEqual(bad["status"], "failed")
        self.assertEqual([d["ordinal"] for d in bad["differences"]], [0, 1])


if __name__ == "__main__":
    unittest.main()
