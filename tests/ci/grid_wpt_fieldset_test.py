"""Exercise fieldset host selection, native subgrid payloads, and strict gutter checks."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import crashtests, fieldset, gutter_panels, inventory, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


class GutterTest(unittest.TestCase):
    def test_block_reference_is_physical_and_independent(self):
        outer = {"display": "inline-block", "border": "2px solid blue", "inline-size": "81px",
                 "writing-mode": "vertical-rl", "vertical-align": "top"}
        child = {"block-size": "75px", "overflow": "scroll"}
        leaf = {"inline-size": "41px", "block-size": "49px", "background": "green"}
        panel = [], 1, "div", outer, child, leaf
        target = gutter_panels._block(panel)
        self.assertEqual(target["expected_frame"], [79, 85])
        self.assertEqual(target["expected_client"], [2, 2, 58, 68, 1, 1])
        self.assertEqual(target["expected_rectangles"][-1], [11, 2, 49, 41, 0, 128, 0])
        child.update(overflow="hidden", **{"scrollbar-gutter": "stable"})
        self.assertEqual(gutter_panels._block(panel)["expected_client"], [2, 2, 75, 68, 0, 0])
        leaf["inline-size"] = "70px"
        with self.assertRaisesRegex(ValueError, "reflow"):
            gutter_panels._block(panel)

    def test_no_tolerance_for_wrong_or_missing_client_and_ink(self):
        row = dict(kind="reftest", property="gutter-panel", declarations="display:grid",
                   expected_client=[2, 2, 51, 54, 1, 1], expected_frame=[72, 71],
                   expected_rectangles=[[2, 2, 50, 49, 0, 128, 0]])
        value = "2 2 51 54 1 1 | 72 71 0 : 2 2 50 49 0 128 0"
        self.assertEqual(reftest.compare(row, value)["status"], "passed")
        for wrong in ["", value.partition("|")[2], value.replace("51", "52"), value.replace("1 1 |", "1 0 |"),
                      value.replace("72", "73"), value.replace("128", "127"), value.replace("50", "49")]:
            self.assertEqual(reftest.compare(row, wrong)["status"], "failed")
        native = dict(row, reference_case=dict(row), compare_baseline=False)
        self.assertEqual(reftest.compare(native, value, [("ok", value)])["status"], "failed")
        native["reference_case"]["declarations"] = "display:inline-grid"
        self.assertEqual(reftest.compare(native, value, [])["status"], "failed")
        self.assertEqual(reftest.compare(native, value, [("error", value)])["status"], "failed")
        self.assertEqual(reftest.compare(native, value, [("ok", value)])["status"], "passed")

    def test_unreviewed_legend_not_admitted(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp) / fieldset.FIRST
            p.write_text("<fieldset><legend>changed</legend></fieldset>", encoding="ascii")
            with self.assertRaisesRegex(ValueError, "unreviewed"):
                fieldset.crash(Path(tmp), p.name)
            row, = crashtests.collect(Path(tmp), [p.name], None)[p.name]
            self.assertEqual(row["kind"], "unsupported")


@unittest.skipUnless(GRID.is_dir(), "requires WPT checkout")
class ControlTest(unittest.TestCase):
    def test_two_empty_fieldsets_explicitly_exercise_different_native_paths(self):
        results = crashtests.collect(GRID, [fieldset.FIRST, fieldset.LANES], None)
        for name, rows in results.items():
            row, = rows
            self.assertEqual(row["property"], "fieldset-crash")
            self.assertEqual(row["expected"], ["no crash"])
            box = row["context"]
            self.assertEqual(box["grid_profile"], int(name == fieldset.LANES))
            self.assertEqual(box["first_line_rule"], name == fieldset.FIRST)
            self.assertEqual((box["margin_left"], box["padding_right"], box["border_top"]), (2, 12, 2))
            self.assertIn("inline-grid" if name == fieldset.FIRST else "grid-lanes", row["declarations"])

    def test_control_panels_keep_shared_rows_and_two_distinct_hosts(self):
        name = fieldset.CONTROL
        files = inventory.inventory(GRID, list(fieldset.DIGESTS))
        a, b = reftest.collect(GRID, files, [name], None)[name]
        self.assertTrue(a["context"]["fieldset_host"])
        self.assertTrue(b["context"]["button_host"])
        self.assertNotEqual(protocol.request(0, a), protocol.request(0, b))
        for row in (a, b):
            host, = row["children"]
            self.assertIn("grid-template-rows:subgrid", host["template"])
            self.assertEqual(host["children"][0]["declarations"], "grid-row-start:2")
            self.assertEqual(host["fill_r"], 255)
            self.assertEqual(row["expected_rectangles"], [[0, 0, 100, 100, 0, 128, 0]])

    def test_gutters_retain_modes_fieldset_and_writing_direction(self):
        files = inventory.inventory(GRID, list(gutter_panels.DIGESTS))
        names = sorted(gutter_panels.NAMES)
        cases = reftest.collect(GRID, files, names, None)
        for name in names:
            self.assertEqual(len(cases[name]), 6)
            for i, row in enumerate(cases[name]):
                child, = row["children"]
                self.assertEqual(child["fieldset"], "002" in name)
                self.assertEqual(child["stable"], i >= 2)
                self.assertEqual(child["overflow_mode"], [1, 0, 2][i//2])
                self.assertEqual("vertical-rl" in row["declarations"], bool(i % 2))
                self.assertEqual("vertical-rl" in child["template"], bool(i % 2))
                if "row-scrollbar" in name:
                    self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))
                else:
                    self.assertEqual(row["expected_frame"], [85, 85])
                    self.assertNotIn("expected_client", row["context"])


if __name__ == "__main__":
    unittest.main()
