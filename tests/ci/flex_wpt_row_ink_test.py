"""Check the labelled row compositor separately from flex geometry."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference, reference_labels


class RowInk(unittest.TestCase):
    def setUp(self):
        self.case = dict(kind="reftest", comparison="fixed-control-border-boxes",
            boxes=[dict(children=[{}])], expected=[[[0, 0, 10, 10], [0, 0, 5, 5]]],
            surface={"labels": [dict(fill=255, border=False, items=[dict(text="X", fill=65280, left=0)])]},
            row_controls=[dict(fill=255, border=False, items=[dict(text="X", fill=65280, left=0)])])
        self.layout = "0 0 10 10 0 0 5 5 | "
        self.ink = "3 R 0 0 10 10 0 0 255 R 0 0 5 5 0 255 0 G 58 1 0 1 1 1 0 0 0 ab"
        self.glyph = "1 G 58 1 0 1 1 1 0 0 0 ab"

    def compare(self, ink):
        return evaluate.compare(self.case, [("ok", self.layout + ink), ("ok", self.glyph)])

    def test_native_background_glyph_and_alpha_are_compared(self):
        self.assertEqual(self.compare(self.ink)["status"], "passed")
        for mutation in (self.ink.replace("0 255 0", "0 250 0"), self.ink.replace("ab", "ac"),
                         self.ink.replace("1 0 1 1", "1 1 1 1")):
            self.assertEqual(self.compare(mutation)["status"], "failed")

    def test_missing_text_and_unrelated_probe_are_rejected(self):
        with self.assertRaises(ValueError):
            self.compare("2 R 0 0 10 10 0 0 255 R 0 0 5 5 0 255 0")
        self.glyph = self.glyph.replace("58", "59")
        with self.assertRaises(ValueError):
            self.compare(self.ink)

    @unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "needs pinned WPT tree")
    def test_source_and_font_requests_exclude_control_placement(self):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        name = "flexbox_flex-1-1-N-shrink.html"
        row = inventory.inventory(folder, names)[name]
        with patch.object(reference_labels, "defaults", return_value=("Example", 16)), \
             patch("flex_wpt_support.reference_rows.defaults", return_value=("Example", 16)):
            case, = reference.collect(folder / name, row, object())
        queries = protocol.requests(case)
        self.assertTrue(queries[0].startswith("panel labels "))
        self.assertEqual(len(queries), 5)
        for q in queries[1:]:
            self.assertTrue(q.startswith("panel glyph "))
            self.assertNotIn("width", q)
            self.assertNotIn("height", q)
        other = deepcopy(case)
        other.update(expected=[], row_controls=[])
        self.assertEqual(protocol.requests(other), queries)


if __name__ == "__main__":
    unittest.main()
