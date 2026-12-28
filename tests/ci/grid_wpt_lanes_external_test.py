"""External Grid Level 3 matches require verified blanks and full text frames."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, lanes_blank, lanes_writing, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID
BLANK = "grid-lanes/track-sizing/auto-repeat/intrinsic-auto-repeat/row-auto-repeat-auto-028.html"
FRAMES = "grid-lanes/intrinsic-sizing/grid-lanes-contain-intrinsic-size-008.html"


class ExternalLanesTest(unittest.TestCase):
    def test_only_verified_blank_match(self):
        with tempfile.TemporaryDirectory() as temp:
            grid = Path(temp) / corpus.GRID
            grid.mkdir(parents=True)
            fake = grid / lanes_blank.REF
            fake.parent.mkdir()
            fake.write_text("<!doctype html><title>Empty</title>")
            with self.assertRaisesRegex(ValueError, "unverified"):
                lanes_blank.pair(grid, BLANK, None)

    def test_blank_also_checks_every_native_box(self):
        row = dict(property="lane-blank", reference=lanes_blank.REF, context=dict(width=784),
                   children=[dict(width=100) for _ in range(3)])
        value = "0 0 784 0 0 0 100 0 100 0 100 0 200 0 100 0 :" + " 0"*32 + " | "
        self.assertEqual(reftest.compare(row, value)["status"], "passed")
        for bad in ("", " | ", value[:-3], value.replace("200", "NaN"), value.replace("100 0 200", "100 1 200"),
                    value.replace("100 0 200", "0 0 200"), value.replace("0 |", "1 |"),
                    value.replace("784", "0"), value + "0 0 1 1 255 0 0"):
            with self.subTest(bad=bad):
                self.assertEqual(reftest.compare(row, bad)["status"], "failed")
        with self.assertRaisesRegex(ValueError, "empty expected"):
            reftest.compare(dict(expected_rectangles=[]), "")

    def frames(self, left=None, right=None, frame=None):
        test, match, nodes = [], [], []
        for mode in ("vertical-rl", "vertical-lr", "horizontal-tb"):
            edge = {"width": "max-content", "border-left-width": "1px", "border-left-style": "solid",
                    "margin-top": "3px"}
            child = {"writing-mode": mode, "padding-left": "11px", "border-right-width": "5px",
                     "border-right-style": "solid", "background-color": "rgb(10, 20, 30)"}
            nodes.extend([dict(tag="div", parent=-1, text="", line=1),
                          dict(tag="div", parent=len(nodes), text="Hello", line=2)])
            test.extend([edge | (frame or {}), child | {"display": "grid-lanes", "contain": "size",
                         "contain-intrinsic-width": "70px", "contain-intrinsic-height": "80px"} | (left or {})])
            match.extend([edge, child | {"width": "70px", "height": "80px"} | (right or {})])
        return lanes_writing.requests(nodes, test, nodes, match, "ref.html")

    def test_frames_take_independent_dimensions_and_text(self):
        a, b, c = self.frames()
        self.assertEqual(a["frame_margins"], (3, 0, 0, 0))
        inner, label = a["children"]
        self.assertEqual((inner["inner_width"], inner["padding_left"], inner["border_right"]), (70, 11, 5))
        self.assertTrue(label["vertical"] and label["vertical_rl"])
        self.assertTrue(b["children"][1]["vertical"] and not b["children"][1]["vertical_rl"])
        self.assertFalse(c["children"][1]["vertical"])
        self.assertNotIn("width", inner)
        self.assertNotIn("inner_width", a["reference_case"]["children"][0])
        other = self.frames(right={"width": "71px"})[0]
        self.assertEqual(protocol.request(0, a), protocol.request(0, other))
        self.assertNotEqual(protocol.request(0, a["reference_case"]), protocol.request(0, other["reference_case"]))
        self.assertEqual(reftest.compare(a, "1 1 : 0 0 1 1 1 2 3", [("ok", "1 1 : 0 0 1 1 1 2 3")])["status"],
                         "failed")

    def test_reject_decorations_and_margin_differences(self):
        for kwargs in (dict(frame={"margin-top": "1px"}), dict(left={"width": "20px"}),
                       dict(left={"::after": {}}), dict(right={"display": "grid"}),
                       dict(left={"writing-mode": "sideways-rl"}), dict(frame={"opacity": "0.7"})):
            with self.subTest(kwargs=kwargs), self.assertRaises(ValueError):
                self.frames(**kwargs)

    @unittest.skipUnless((GRID / lanes_blank.REF).is_file() and cascade.browser_path(),
                         "requires pinned WPT references and CSS cascade")
    def test_external_matches_in_pinned_corpus(self):
        names = [BLANK, FRAMES]
        rows = reftest.collect(GRID, inventory.inventory(GRID, names), names, cascade.browser_path())
        blank, = rows[BLANK]
        self.assertEqual(blank["property"], "lane-blank")
        self.assertTrue(blank["context"]["lane_intrinsic"])
        self.assertIn("repeat(auto-fill, auto)", blank["declarations"])
        self.assertEqual([child["height_percent"] for child in blank["children"]], [100]*3)
        self.assertEqual([row["property"] for row in rows[FRAMES]], ["lane-frame"]*3)
        self.assertTrue(all(row["reference_case"]["context"]["fixed_reference"] for row in rows[FRAMES]))


if __name__ == "__main__":
    unittest.main()
