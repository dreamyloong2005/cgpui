"""Grid-model underlays retain the influencing CSS on its originating box."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import backdrop, cascade, grid_model_paint, inventory, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


class ModelPaintTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [dict(tag="div", line=i+1, text="", attrs={}, parent=p)
                      for i, p in enumerate((-1, -1, 1, 1))]
        self.styles = [
            {"position": "absolute", "z-index": "-1", "width": "64px", "height": "34px",
             "background-color": "rgb(255, 0, 0)"},
            {"display": "inline-grid", "column-width": "23px", "column-gap": "11px"},
            {"width": "64px", "height": "17px", "background-color": "rgb(0, 128, 0)", "float": "right"},
            {"width": "64px", "height": "17px", "background-color": "rgb(0, 128, 0)",
             "vertical-align": "-20%", "clear": "both"},
        ]

    def request(self):
        return grid_model_paint.request(self.nodes, self.styles, 0, False)

    def test_forwarded_to_native_at_the_correct_scope(self):
        self.assertTrue(grid_model_paint.matches(self.styles, 0))
        with self.assertRaisesRegex(ValueError, "unknown inline grid origin"):
            backdrop.peel(self.nodes, self.styles, 0)
        row, paint = self.request()
        self.assertEqual(paint, [[0, 0, 64, 34, 255, 0, 0]])
        self.assertEqual(row["declarations"], "display:inline-grid;column-gap:11px;column-width:23px")
        self.assertTrue(row["context"]["body_strut"])
        self.assertEqual([r["declarations"] for r in row["children"]], ["float:right", "vertical-align:-20%;clear:both"])
        self.styles[1]["display"] = "grid"
        block, _ = self.request()
        self.assertNotIn("body_strut", block["context"])
        self.assertIn(protocol.encode("float:right"), protocol.request(0, block))

    def test_unsupported_context_never_falls_back_to_assumed_origin(self):
        for i, k, value in [(0, "top", "1px"), (1, "vertical-align", "middle"), (1, "float", "right"),
                            (2, "column-width", "10px"), (3, "position", "absolute")]:
            with self.subTest(i=i, key=k), self.assertRaises(ValueError):
                self.styles[i][k] = value
                try:
                    self.request()
                finally:
                    del self.styles[i][k]
        self.nodes[3]["parent"] = 2
        with self.assertRaises(ValueError):
            self.request()

    def test_backdrop_mismatch_remains_visible(self):
        row, layers = self.request()
        row.update(backdrop=layers, expected_rectangles=[[0, 0, 64, 34, 0, 128, 0]])
        commands = "0 0 64 17 0 128 0 0 17 64 17 0 128 0"
        self.assertEqual(reftest.compare(row, commands)["status"], "passed")
        bad = reftest.compare(row, commands.replace("0 17 64 17", "0 17 64 16"))
        self.assertEqual(bad["status"], "failed")
        self.assertEqual(bad["differing_pixels"], 64)

    @unittest.skipUnless(GRID.is_dir() and cascade.browser_path(), "requires WPT cache and CSS cascade")
    def test_pinned_grid_and_inline_pairs(self):
        names = [f"grid-model/grid-{prefix}{prop}-001.html" for prefix in ("", "inline-")
                 for prop in ("float", "multicol", "vertical-align")]
        rows = reftest.collect(GRID, inventory.inventory(GRID, names), names, cascade.browser_path())
        for name in names:
            row, = rows[name]
            self.assertEqual(row["kind"], "reftest", row)
            self.assertEqual("body_strut" in row["context"], "inline-" in name)
            self.assertEqual(row["backdrop"], [[0, 0, 100, 100, 255, 0, 0]])
            self.assertEqual(row["expected_rectangles"], [[0, 0, 100, 100, 0, 128, 0]])
            if "float" in name:
                self.assertEqual(row["children"][0]["declarations"], "float:left")
            elif "multicol" in name:
                self.assertIn("column-width:50px", row["declarations"])
            else:
                self.assertEqual(row["children"][1]["declarations"], "vertical-align:125px")


if __name__ == "__main__":
    unittest.main()
