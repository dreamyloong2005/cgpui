"""Sticky viewport selection and propagation of in-flow child overflow."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, geometry, layout_scroll_offsets as offsets, protocol
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


class ScrollOffsetsTest(unittest.TestCase):
    def test_classic_alignment_files_are_pinned_before_cascade(self):
        with tempfile.TemporaryDirectory() as tmp:
            for name in offsets.DIGESTS:
                path = Path(tmp) / name
                path.parent.mkdir(exist_ok=True)
                path.write_text('<div><script>checkLayout(".grid")</script></div>')
                row, = geometry.collect(Path(tmp), [name], object())[name]
                self.assertEqual(row["kind"], "unsupported")
                self.assertIn("unreviewed", row["reason"])

    def test_unequal_or_decorated_scroll_viewport_is_not_collapsed(self):
        nodes = [dict(parent=i-1, line=i+1, attrs={}, text="") for i in range(4)]
        nodes[0]["attrs"]["data-expected-scroll-height"] = "84"
        style = dict(width="28px", height="42px")
        port = dict(style, selected=True, **offsets.AUTO)
        grid = dict(style, display="grid")
        leaf = dict(position="relative", top="100%", height="42px")
        for a, b, c in ((dict(port, height="39px"), grid, leaf),
                        (port, dict(grid, **{"padding-top": "1px"}), leaf),
                        (port, dict(grid, **{"overflow-y": "hidden"}), leaf)):
            with self.assertRaises(ValueError):
                offsets.cases(offsets.RELATIVE, nodes, [a, b, {}, c])
        row, = offsets.cases(offsets.RELATIVE, nodes, [port, grid, {}, dict(leaf, bottom="1%")])
        self.assertEqual(row["kind"], "unsupported")
        row, = offsets.cases(offsets.RELATIVE, nodes, [port, grid, {}, leaf])
        self.assertEqual(row["kind"], "geometry")
        wire = protocol.request(0, row)
        nodes[0]["attrs"]["data-expected-scroll-height"] = "957"
        changed, = offsets.cases(offsets.RELATIVE, nodes, [port, grid, {}, leaf])
        self.assertEqual(protocol.request(0, changed), wire)
        changed, = offsets.cases(offsets.RELATIVE, nodes, [port, grid, {}, dict(leaf, top="50%")])
        self.assertNotEqual(protocol.request(0, changed), wire)

    @unittest.skipUnless((GRID / offsets.RELATIVE).exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_sticky_and_relative_items_keep_authored_offset_inputs(self):
        rows = geometry.collect(GRID, offsets.DIGESTS, cascade.browser_path())
        for source, dimension, side, origin in (("column", "height", "top", "y"), ("row", "width", "left", "x")):
            for suffix in ("001", "002"):
                outer, inner = rows[offsets.STICKY.format(source, suffix)]
                for row, width, offset in ((outer, 500, -30), (inner, 400, 0)):
                    self.assertEqual(len(row["checks"]), 6)
                    children = row["children"]
                    self.assertEqual([b[side] for b in children[:3]],
                                     [0, 0, 0] if suffix == "001" else [40, 100, 290])
                    for child in children[:3]:
                        self.assertEqual(child["sticky_" + origin], offset)
                        self.assertEqual(child["sticky_" + dimension], width)
                    self.assertNotIn("sticky_" + origin, children[3])
                    wire = protocol.request(0, row)
                    row["checks"][0].update(value=230, authored="230")
                    self.assertEqual(protocol.request(0, row), wire)
        relative = rows[offsets.RELATIVE]
        self.assertEqual(len(relative), 4)
        for i, row in enumerate(relative):
            self.assertTrue(row["context"]["measure_scroll"])
            item, = row["children"]
            self.assertTrue(item["relative_host"])
            self.assertNotIn("template", item)
            leaf, = item["children"]
            self.assertIn("bottom:-100%" if i == 1 else "top:100%", leaf["declarations"])
        self.assertIn("row-gap:20px", relative[-1]["declarations"])
        self.assertIn("span 2", relative[-1]["children"][0]["declarations"])


if __name__ == "__main__":
    unittest.main()
