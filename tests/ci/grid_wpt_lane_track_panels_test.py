"""Review the non-pixel proof conditions for Grid Lanes track sizing."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import cascade, inventory, lanes_track_images as images, lanes_track_panels as panels
from grid_wpt_support import protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
GROUP = "grid-lanes/track-sizing"


class LaneTracks(unittest.TestCase):
    def test_distinct_transparent_widths_do_not_hide_changed_placeholders(self):
        row = dict(context=dict(width=200), reference_case=dict(context=dict(width=150)))
        image = [[100*(i//3), 110*(i%3), 90, 100] for i in range(6)]
        a = [[0, 0, 200, 400], *image]
        b = [[0, 0, 150, 400], *image]
        self.assertEqual(images.compare(row, a, b)["status"], "passed")
        b[2] = [0, 109.99, 90, 100]
        self.assertEqual(images.compare(row, a, b)["status"], "failed")
        for invalid in (a[1:], a[:-1], a[:6]+[a[1]], b):
            with self.assertRaisesRegex(ValueError, "image boxes"):
                images.compare(row, invalid, b)

    def test_dynamic_script_and_missing_asset_contract(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            script = root/panels.RESIZE
            script.parent.mkdir(parents=True)
            script.write_text("<script>other()</script>", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "unreviewed"):
                panels.source(script, root)
            for data in (images.HINTS, images.HINTS | {"src": "../"+images.URL},
                         images.HINTS | {"src": images.URL, "alt": "extra"}):
                with self.assertRaisesRegex(ValueError, "image attributes"):
                    images.MissingResource.replaced(None, "img", data, {})

    @unittest.skipUnless((GRID/GROUP).is_dir() and cascade.browser_path(), "requires WPT and Chromium")
    def test_pinned_track_sizing_diagrams(self):
        paths = sorted(p.relative_to(GRID).as_posix() for p in (GRID/GROUP).rglob("*.html"))
        files = inventory.inventory(GRID, paths)
        names = [n for n in paths if files[n]["type"] == "reftest" and
                 (n in (panels.RESIZE, panels.FLEX) or
                  any(p.fullmatch(n) for p in (images.PATH, panels.CUSTOM, panels.ROWS)))]
        checks = reftest.collect(GRID, files, names, cascade.browser_path())
        self.assertEqual(len(names), 13)
        self.assertEqual(sum(map(len, checks.values())), 19)
        for name, rows in checks.items():
            for row in rows:
                self.assertEqual(row["kind"], "reftest", name)
                self.assertEqual(row["context"]["grid_profile"], 1)
                if target := row.get("reference_case"):
                    self.assertNotEqual(protocol.request(0, row), protocol.request(0, target))
                if images.PATH.fullmatch(name):
                    self.assertEqual(row["absent_resource"], images.URL)
                    self.assertEqual(len(row["children"]), 6)
                    self.assertFalse(any("image_width" in c for c in row["children"]))
                    self.assertEqual(reftest.compare(row, "", [])["status"], "failed")
        changed = checks[panels.RESIZE][0]
        self.assertEqual(changed["to"], "resize-first")
        self.assertEqual(changed["children"][0]["height"], 250)
        self.assertEqual(changed["context"]["next_height"], 125)
        self.assertEqual(checks[panels.FLEX][0]["to"], "flex-grow")


if __name__ == "__main__":
    unittest.main()
