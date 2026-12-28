from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import crashtests, paged_grid as pages, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
FILES = {pages.PRINT: dict(single_match=True, references=[pages.REFERENCE]), pages.REFERENCE: {}}


class PrintGridTest(unittest.TestCase):
    def test_reject_changes(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for name in pages.DIGESTS:
                (root / name).write_text("<div></div>")
            test, = reftest.collect(root, FILES, [pages.PRINT], None)[pages.PRINT]
            column, = crashtests.collect(root, [pages.TALL], None)[pages.TALL]
            for row in (test, column):
                self.assertEqual(row["kind"], "unsupported")
                self.assertIn("unreviewed", row["reason"])

    def test_comparison_cannot_omit_or_shift_a_page(self):
        row = dict(property="print-grid", context=dict(viewport_width=800, viewport_height=600))
        boxes = "8 248 160 240 128 0 128 400 248 160 240 128 0 128"
        pair = boxes + "|" + boxes.replace("248", "0")
        ref = [("ok", pair)]
        self.assertEqual(reftest.compare(row, pair, ref)["status"], "passed")
        for value in [boxes, pair + "|", pair + "|" + boxes, pair.replace("248", "247"),
                      pair.replace("400 0", "400 1"), "|", "bad|paint"]:
            self.assertEqual(reftest.compare(row, value, ref)["status"], "failed")
        for bad in [[], [("error", pair)], [("ok", "|")], [("ok", boxes)]]:
            self.assertEqual(reftest.compare(row, pair, bad)["status"], "failed")

    @unittest.skipUnless(GRID.is_dir(), "requires local WPT cache")
    def test_native_input_shape(self):
        landscape, portrait = reftest.collect(GRID, FILES, [pages.PRINT], None)[pages.PRINT]
        for row, height in ((landscape, 240), (portrait, 320)):
            ref = row["reference_case"]
            self.assertEqual(row["context"]["caption"], height)
            self.assertEqual([b["new_page"] for b in ref["children"]], [False, True])
            self.assertEqual([len(b["children"]) for b in ref["children"]], [2, 2])
            block, = row["children"]
            self.assertEqual(len(block["children"]), 4)
            self.assertTrue(all(child["height"] == height and child["template"] == "contain:size"
                                for child in block["children"]))
            self.assertNotEqual(protocol.request(0, row), protocol.request(0, ref))
        trigger = pages.column(GRID)
        self.assertEqual(trigger["context"]["column_count"], 2)
        self.assertEqual(trigger["children"][0]["declarations"], "padding-top:4294967295%;padding-bottom:16777216%")
