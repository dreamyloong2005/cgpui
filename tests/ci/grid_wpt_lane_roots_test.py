"""Guard exact empty paint, preserved layout containment and native SVG percentages."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import cascade, inventory, lanes_roots, reftest, reftest_paint
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


class LaneRoots(unittest.TestCase):
    def test_empty_requires_caption_and_box(self):
        p = dict(tag="p", text="Caption.", parent=-1, attrs={})
        root = dict(tag="div", text="", parent=-1, attrs={}, line=3)
        styles = [{"selected": True}, {"display": "grid-lanes", "selected": True}]
        def make(a, b, css=styles):
            return lanes_roots._empty([p, a], css, [b], styles[:1], "caption.html")
        row = make(root, p)
        for value in ("", "784 0 : extra", "783 0 : ", "784 0.01 : "):
            self.assertEqual(reftest_paint.compare(row, value)["status"], "failed")
        self.assertEqual(reftest_paint.compare(row, "784 0 : ")["status"], "passed")
        with self.assertRaises(ValueError):
            make(root, dict(p, text="Unexpected."))
        with self.assertRaises(ValueError):
            make(dict(root, text="abc"), p)
        with self.assertRaises(ValueError):
            make(root, p, [styles[0], dict(styles[1], height="1px")])

    def test_svg_does_not_admit_arbitrary_attributes(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"image.html"
            for v in ('viewBox="0 0 2 0"', 'onload="return"', 'viewBox="0 0 2 3" opacity="0.5"'):
                path.write_text(f'<svg width="100" height="100" style="width:100%" {v}></svg>', encoding="utf8")
                with self.assertRaises(ValueError):
                    lanes_roots.source(path, path.parent)

    @unittest.skipUnless((GRID/lanes_roots.PANELS).is_file() and cascade.browser_path(), "requires WPT and Chromium")
    def test_pinned_roots(self):
        paths = sorted(p.relative_to(GRID).as_posix() for p in (GRID/"grid-lanes").glob("*.html"))
        files = inventory.inventory(GRID, paths)
        names = [lanes_roots.SVG, lanes_roots.PANELS, *(n for n in paths if lanes_roots.EMPTY.fullmatch(n))]
        results = reftest.collect(GRID, files, names, cascade.browser_path())
        self.assertEqual(sum(map(len, results.values())), 7)
        for rows in results.values():
            for row in rows:
                self.assertEqual(row["kind"], "reftest")
                self.assertEqual(row["context"]["grid_profile"], 1)
        panels = results[lanes_roots.PANELS]
        self.assertEqual({("contain:layout" in row["declarations"], row["context"].get("hidden", False))
                          for row in panels}, {(a, b) for a in (True, False) for b in (True, False)})
        svg = results[lanes_roots.SVG][0]
        self.assertEqual(svg["children"][0]["width_percent"], 100)
        self.assertEqual(svg["children"][0]["natural_width"], 100)
        self.assertTrue(svg["children"][0]["hidden"])
        self.assertNotIn("width", svg["children"][0])
        self.assertEqual(svg["expected_rectangles"], [[0, 0, 100, 100, 0, 128, 0]])


if __name__ == "__main__":
    unittest.main()
