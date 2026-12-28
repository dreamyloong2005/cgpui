"""Independent expectations for Grid static positions and containing-block changes."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import abspos_changes as changes, abspos_frames as frames, abspos_static, abspos_writing
from grid_wpt_support import cascade, inventory, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
OUTLINE = "abspos/positioned-grid-descendant-containing-block-008.html"
STATIC = "abspos/descendant-static-position-001.html"
INK = {"background-color": "rgb(0, 128, 0)"}
BOX = dict(selected=True, width="100px", height="100px")


def div(parent=-1, text="", color="black"):
    return dict(parent=parent, tag="div", line=1, text=text, attrs={"style": f"outline: 1px solid {color};"})


def outline(width="40px", color="blue"):
    edges = {"outline-style": "solid"}
    test = [div(), div(0, color="red"), div(1, color="blue")]
    ref = [div(), div(0, color="red"), div(0, color=color)]
    pos = dict(BOX, position="absolute", left="0px", top="0px") | edges
    root = dict(BOX, position="relative") | edges
    test_css = [root | {"display": "grid", "grid-template-columns": "100px", "grid-template-rows": "100px"},
                edges | {"selected": True}, dict(BOX, width="40%", position="absolute") | INK | edges]
    match_css = [root, pos, dict(pos, width=width) | INK]
    return frames.requests(test, test_css, ref, match_css, "ref", OUTLINE)[0]


def stream(rectangles):
    return " ".join(str(value) for layer in rectangles for value in layer)


class AbsposFramesTest(unittest.TestCase):
    def test_outlines_preserve_every_visible_strip_and_do_not_feed_geometry(self):
        row = outline()
        self.assertEqual(len(row["expected_rectangles"]), 13)
        actual = stream(row["expected_rectangles"])
        self.assertEqual(reftest.compare(row, actual)["status"], "passed")
        for other in (outline(width="39px"), outline(color="red")):
            self.assertEqual(protocol.request(0, row), protocol.request(0, other))
            self.assertEqual(reftest.compare(other, actual)["status"], "failed")
        self.assertEqual(reftest.compare(row, stream(row["expected_rectangles"][:-1]))["status"], "failed")
        for color in ("orange", "black;outline-style: solid", "blue !important"):
            with self.assertRaises(ValueError):
                outline(color=color)

    def test_unknown_mutations_and_loose_captions_are_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            for name in changes.HASHES:
                p = Path(tmp)/name
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_text("<div></div><script>scrollTo(0,1)</script>", encoding="utf-8")
                with self.assertRaisesRegex(ValueError, "unreviewed"):
                    reftest.fixture_input(name, Path(tmp), False)
            p = Path(tmp)/STATIC
            for body in ("wrong", "There should be no red:<div></div>extra",
                         "There should be no red:<script>alert(0)</script>"):
                p.write_text(body, encoding="utf-8")
                with self.assertRaises(ValueError):
                    reftest.fixture_input(STATIC, Path(tmp), False)

    def test_float_box_uses_original_width_and_both_colors(self):
        pair = [dict(BOX, **INK, float="left"), dict(BOX, **{"background-color":"rgb(255, 0, 0)"}, float="left")]
        s = {"position":"absolute", "grid-column-start":"2", "grid-column-end":"3"}
        item = abspos_static._pair(div(), s, pair, False)
        self.assertEqual((item["float_width"], item["first_g"], item["second_r"]), (100, 128, 255))
        self.assertIn("grid-column-start:2", item["declarations"])
        for wrong in (dict(pair[0], width="90px"), dict(pair[0], float="right"), BOX):
            with self.assertRaises(ValueError):
                abspos_static._pair(div(), s, [pair[0], wrong], False)
        with self.assertRaises(ValueError):
            abspos_static._pair(div(), s, pair[:1], False)

    def test_reference_uses_physical_start_edges_and_requires_two_glyphs(self):
        mode = {"writing-mode": "vertical-rl", "direction": "rtl"}
        css = [BOX | INK | mode, dict(BOX, width="20px", height="30px") | INK | mode | abspos_writing.FONT]
        row = abspos_writing._block([div(), div(0, "XX")], css)
        self.assertEqual(row["expected_rectangles"][-1], [90, 80, 10, 20, 0, 0, 0])
        with self.assertRaises(ValueError):
            abspos_writing._block([div(), div(0, "X")], css)
        with self.assertRaises(ValueError):
            abspos_writing._block([div(), div(0, "XX")], [css[0], dict(css[1], height="10px")])

    @unittest.skipUnless((GRID / STATIC).exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_pinned_panels_keep_operands_and_dynamic_history(self):
        counts = {key:1 for key in (*changes.HASHES, frames.FIXED, frames.VIEWPORT, frames.RTL, frames.DEEP)}
        counts.update({changes.SWAP:2, abspos_writing.SIZING:6, abspos_writing.WRITING:12})
        counts.update({f"abspos/descendant-static-position-00{i}.html":6 if i % 2 == 0 else 5 for i in range(1, 5)})
        counts.update({f"abspos/positioned-grid-descendant-containing-block-{i:03}.html":1 for i in (8, 9, 10, 12, 13)})
        names = list(counts)
        refs = [row["references"][0] for row in inventory.inventory(GRID, names).values()]
        files = inventory.inventory(GRID, names+[r for r in refs if not r.startswith("../")])
        results = reftest.collect(GRID, files, names, cascade.browser_path())
        for name, count in counts.items():
            self.assertEqual(len(results[name]), count, name)
            for row in results[name]:
                self.assertEqual(row["kind"], "reftest", name)
                if "reference_case" in row:
                    self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))
                else:
                    self.assertTrue(row.get("expected_rectangles"))
        initial, moved = results[changes.SWAP]
        self.assertNotIn("cb_width", initial["children"][0])
        self.assertEqual(moved["children"][0]["cb_width"], 100)
        self.assertEqual(initial["expected_rectangles"][-1][2:4], [75, 75])
        self.assertEqual(moved["expected_rectangles"][-1][2:4], [37.5, 37.5])
        wrong = stream(moved["expected_rectangles"][1:])
        self.assertEqual(reftest.compare(initial, wrong)["status"], "failed")
        self.assertNotIn("absolute", results[changes.CHANGE][0]["children"][0])
        self.assertTrue(results[frames.FIXED][0]["children"][0]["fixed"])
        self.assertEqual(results[frames.VIEWPORT][0]["children"][0]["cb_x"], -58)
        self.assertIn("contain:strict", results[changes.CONTAIN][0]["to"])
        self.assertTrue(results[abspos_writing.SIZING][-1]["children"][0]["rtl_lines"])
        anchor = results[STATIC][-1]["children"][0]
        self.assertEqual(anchor["padding_left"], 3)
        self.assertIn("grid-column-start:2", anchor["children"][0]["declarations"])
        row, = results[changes.INSERT]
        self.assertTrue(row["children"][0]["visibility_hidden"])
        self.assertEqual(reftest.compare(row, stream(row["expected_rectangles"][:1]))["status"], "failed")


if __name__ == "__main__":
    unittest.main()
