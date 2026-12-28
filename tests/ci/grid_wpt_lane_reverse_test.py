"""Native reverse placement and independent fixed-strip references."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import cascade, inventory, lanes_reverse, lanes_reverse_strips, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
GROUP = "grid-lanes/tentative/item-placement/"


class ReversePlacement(unittest.TestCase):
    def test_strip_refuses_shrink_and_preserves_dom_order(self):
        def strip(room, margin):
            nodes = [dict(text="") for _ in range(5)]
            css = [{}, {"width": room}, {"display": "flex", "flex-direction": "row-reverse",
                                          "column-gap": "5px"},
                   {"width": "20px", "margin-left": margin}, {"width": "30px"}]
            lanes_reverse_strips._strip(nodes, css, 2, [3, 4])
            return css
        with self.assertRaisesRegex(ValueError, "shrink"):
            strip("64px", "10px")
        with self.assertRaisesRegex(ValueError, "signed"):
            strip("65px", "-2px")
        css = strip("65px", "10px")
        self.assertEqual(css[2]["grid-template-columns"], "30px 30px")
        self.assertEqual(css[2]["justify-content"], "end")
        self.assertEqual(css[3]["grid-column-start"], "2")
        self.assertEqual(css[4]["grid-column-start"], "1")

    @unittest.skipUnless((GRID/GROUP).is_dir() and cascade.browser_path(), "requires WPT and Chromium")
    def test_pinned_reverse_frames(self):
        paths = sorted(p.relative_to(GRID).as_posix() for p in (GRID/GROUP).glob("*.html"))
        files = inventory.inventory(GRID, paths)
        names = [n for n in paths if lanes_reverse.PATH.fullmatch(n)]
        checks = reftest.collect(GRID, files, names, cascade.browser_path())
        self.assertEqual(len(names), 17)
        for name, rows in checks.items():
            row, = rows
            self.assertEqual(row["kind"], "reftest", name)
            self.assertEqual(row["context"]["grid_profile"], 1)
            self.assertTrue(row["context"]["lane_tree"])
            self.assertIn("reverse", row["declarations"])
            target = row["reference_case"]
            self.assertNotEqual(protocol.request(0, row), protocol.request(0, target))
            if "orthogonal" in name:
                for child in row["children"]:
                    self.assertTrue(child["vertical_rl"] and child["center_digit"] and child["sans_serif"])
            if "out-of-flow" in name:
                for c in (row, target):
                    self.assertEqual(sum(bool(b.get("absolute")) for b in c["children"]), 2)
            if "fill-reverse-track-reverse" in name:
                self.assertEqual(len(row["children"]), 12)
                self.assertIn(-110, row["children"][-1].values())
            if name.endswith("reverse-003.html"):
                self.assertTrue(all(b.get("rtl_lines") for b in row["children"]+target["children"]))
            if name.endswith("multi-span-006.html"):
                self.assertEqual(sum(b.get("top") == -40 for b in target["children"]), 3)


if __name__ == "__main__":
    unittest.main()
