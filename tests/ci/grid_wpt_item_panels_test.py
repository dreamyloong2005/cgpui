"""Ensure Grid item WPTs carry sizing, visibility, clipping and update inputs."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, item_offsets, item_panels, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID


class ItemPanels(unittest.TestCase):
    def test_canvas_close_only_for_empty_fallback(self):
        source = '<div><div><canvas width="16" height="4"></div></div>'
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder)/"example.html"
            path.write_text(source)
            doc = item_panels.source(path, path.parent)
            nodes = doc["nodes"]
            frame = {"display": "grid", "width": "0px"}
            host = {"height": "50%"}
            canvas = {"display": "inline", "height": "75%", "aspect-ratio": "auto 16 / 4"}
            row, layers = item_panels.request(nodes, [frame, host, canvas], 0, False)
            self.assertFalse(layers)
            self.assertEqual(row["context"]["width"], 0)
            block, image = row["children"]
            self.assertTrue(block["inline_canvas"] and image["image_canvas"])
            self.assertEqual((block["height_percent"], image["height_percent"]), (50, 75))
            self.assertEqual((image["image_width"], image["image_height"]), (16, 4))
            for diff in ({"height": "6px"}, {"opacity": "0.5"}, {"aspect-ratio": "2 / 1"}):
                with self.assertRaises(ValueError):
                    item_panels.request(nodes, [frame, host, canvas | diff], 0, False)
            for node in ("fallback", "<span></span>", "<script>draw()</script>"):
                path.write_text(source.replace("></div>", ">" + node + "</div>"))
                with self.assertRaises(ValueError):
                    item_panels.source(path, path.parent)

    def test_reject_active_or_extra_vector_content(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder)/"example.html"
            for extra in ('onload="mutate()"', 'width="4"', 'transform="translate(3)"'):
                path.write_text('<div><svg style="background: green; width: 90px;" viewBox="0 0 2 1" '
                                + extra + "></svg></div>")
                with self.assertRaises(ValueError):
                    item_panels.source(path, path.parent)

    def test_dynamic_program_requires_both_reads_and_exact_mutation(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder)/"example.html"
            items = "<span></span>"*3
            tree = '<div class="grid offset">' + items + "<even></even>"*3 + items + "</div>"
            script = item_offsets._SCRIPT
            for bad in (script.replace("document.body.offsetHeight;", "", 1),
                        script.replace(".add(", ".remove("), script + "\nother()"):
                path.write_text(tree + "<script>" + bad + "</script>")
                with self.assertRaises(ValueError):
                    item_offsets.source(path, path.parent, True)
            path.write_text(tree + "<script>" + script + "</script>")
            self.assertNotIn("scripts", item_offsets.source(path, path.parent, True))
            with self.assertRaises(ValueError):
                item_offsets.source(path, path.parent, False)

    @unittest.skipUnless((GRID / "grid-items").exists() and cascade.browser_path(),
                         "requires pinned WPT corpus and CSS cascade")
    def test_real_grid_items(self):
        names = [p.relative_to(GRID).as_posix() for p in (GRID/"grid-items").glob("*.html")]
        tests = [n for n in names if item_panels.PATH.fullmatch(n) or item_offsets.PATH.fullmatch(n)]
        self.assertEqual(len(tests), 15)
        data = reftest.collect(GRID, inventory.inventory(GRID, names), tests, cascade.browser_path())
        for name in tests:
            row, = data[name]
            self.assertEqual(row["kind"], "reftest", row)
            wire = protocol.request(0, row)
            if "contribution-negative" in name:
                self.assertTrue(row["context"]["hidden"])
                self.assertLess(row["children"][0]["margin_left"], 0)
            elif row["property"] == "empty-svg-item":
                leaf, = row["children"]
                self.assertTrue(row["backdrop"])
                self.assertNotIn("natural_width", leaf)
                self.assertIn("viewBox", row["to"])
            elif row["property"] == "item-display":
                self.assertEqual(row["children"][1]["declarations"], "display:none")
                self.assertEqual(row["children"][1]["glyph_r"], 255)
            elif row["property"] == "toggle-left":
                self.assertNotEqual(wire, protocol.request(0, row["reference_case"]))
                self.assertEqual(sum(bool(c.get("offset_target")) for c in row["children"]), 3)
                self.assertNotIn("left:", row["underlying"])
            else:
                self.assertEqual(row["property"], "canvas-item")
                self.assertTrue(row["children"][1]["image_canvas"])
                self.assertNotIn("width", row["children"][1])


if __name__ == "__main__":
    unittest.main()
