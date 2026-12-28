"""Paired native programs for CSS Grid auto-repeat reftests."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID
POSITION = "grid-definition/grid-auto-repeat-positioned-container-001.html"
MAXIMUM = "grid-definition/grid-repeat-max-width-001.html"
RESIZE = "grid-definition/grid-auto-repeat-dynamic-003.html"


class DefinitionPrograms(unittest.TestCase):
    @unittest.skipUnless((GRID/RESIZE).exists() and cascade.browser_path(), "requires pinned WPT and Chromium")
    def test_original_inputs_without_match_geometry(self):
        names = [RESIZE, POSITION, MAXIMUM]
        files = inventory.inventory(GRID, names+[POSITION.replace(".html", "-ref.html")])
        rows = reftest.collect(GRID, files, names, cascade.browser_path())
        for name in names:
            self.assertEqual(rows[name][0]["kind"], "reftest", rows[name])
        resize, = rows[RESIZE]
        self.assertEqual((resize["context"]["initial_minimum"], resize["context"]["final_minimum"]), (0, 60))
        self.assertEqual(resize["context"]["declarations"], "aspect-ratio:1 / 1")
        maximum, = rows[MAXIMUM]
        self.assertEqual(maximum["children"][0]["max_width"], 200)
        self.assertEqual(maximum["context"]["width"], 190)
        self.assertEqual(maximum["to"], "width:min-content")
        read, = rows[POSITION]
        self.assertIn("repeat(auto-fill", read["declarations"])
        self.assertEqual(protocol.request(0, read), protocol.request(0, dict(read, expected_log="wrong")))
        paint = "0 0 5 5 0 255 0"
        trace = read["expected_log"]+" | "+paint
        for actual in (paint, " | "+paint, "wrong | "+paint, trace.replace("255", "120")):
            self.assertEqual(reftest.compare(read, actual, [("ok", paint)])["status"], "failed")
        self.assertEqual(reftest.compare(read, trace, [("ok", paint)])["status"], "passed")


if __name__ == "__main__":
    unittest.main()
