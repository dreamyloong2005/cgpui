"""Native scroll snapshots, inherited gaps, and failure-preserving controls."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import cascade, inventory, lanes_gap, lanes_overflow, lanes_overflow_source as source
from grid_wpt_support import protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


class GapOverflow(unittest.TestCase):
    def test_pinned_scripts_reject_missing_target_and_edits(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/(source.PREFIX+"reverse-001-ref.html")
            path.parent.mkdir(parents=True)
            path.write_text("<script>takeScreenshot()</script>", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "unreviewed"):
                source.source(path, Path(tmp))
        nodes = [dict(parent=-1, attrs={"id": "panel"})]
        action = "document.getElementById('panel').scrollTo(35, 20);"
        wait = "document.documentElement.addEventListener ensureOverlayScrollbarVisible takeScreenshot();"
        with self.assertRaisesRegex(ValueError, "ambiguous"):
            source.attach(nodes, action.replace("panel", "other")+wait)
        source.attach(nodes, action+wait)
        self.assertEqual(nodes[0]["scroll"], (35, 20))

    def test_scroll_thumb_and_one_pixel_paint(self):
        row = dict(kind="reftest", property="lane-overflow", context=dict(bar_width=0),
                   children=[dict(paint_label=True, text_char_0=65), {}])
        row["reference_case"] = row | dict(property="ordinary")
        frame = "100 100 0 0 100 100 1 0 120 100 20 0 : "
        left, right = "0 0 40 30 46 139 87 ", "40 0 60 30 255 127 80 "
        glyph = "G 41 1 39 16 1 1 0 0 0 02 "
        def compare(a, b):
            return lanes_overflow.compare(row, a, [("ok", b)])
        target = frame+left+right+glyph
        self.assertEqual(compare(target, target)["status"], "passed")
        for bad in (target.replace("20 0 :", "19 0 :"), target.replace("120", "121"),
                    target.replace(glyph, ""), target.replace(left, "")):
            self.assertEqual(compare(bad, target)["status"], "failed")
        mismatch = compare(frame+right+glyph+left, target)
        self.assertEqual(mismatch["status"], "failed")
        self.assertEqual(mismatch["differing_pixels"], 1)
        self.assertEqual(mismatch["first_difference"]["expected"], [46, 138, 86])

    @unittest.skipUnless((GRID/"grid-lanes/overflow").is_dir() and cascade.browser_path(), "requires WPT and Chromium")
    def test_pinned_scroll_and_gap_hosts(self):
        paths = sorted(p.relative_to(GRID).as_posix() for group in ("gap", "overflow")
                       for p in (GRID/"grid-lanes"/group).glob("*.html"))
        files = inventory.inventory(GRID, paths)
        names = [n for n in paths if lanes_gap.PATH.fullmatch(n) or source.PATH.fullmatch(n)]
        checks = reftest.collect(GRID, files, names, cascade.browser_path())
        self.assertEqual(len(names), 13)
        self.assertEqual(sum(map(len, checks.values())), 75)
        for name, rows in checks.items():
            for row in rows:
                self.assertEqual(row["kind"], "reftest", name)
                self.assertEqual(row["context"]["grid_profile"], 1)
                self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))
                if source.PATH.fullmatch(name):
                    self.assertEqual(row["property"], "lane-overflow")
                    self.assertEqual(row["context"]["bar_width"], row["reference_case"]["context"]["bar_width"])
        row = checks[source.PREFIX+"reverse-001.tentative.html"][-1]
        self.assertIn("fill-reverse track-reverse", row["declarations"])
        self.assertEqual(row["reference_case"]["context"]["scroll_left"], 35)
        row = checks["grid-lanes/gap/grid-lanes-gap-002.html"][-1]
        self.assertIn("gap: 10px; gap: normal", row["declarations"])
        self.assertEqual(row["to"], "gap:inherit")
        self.assertTrue(row["children"][0]["children"][0]["courier"])


if __name__ == "__main__":
    unittest.main()
