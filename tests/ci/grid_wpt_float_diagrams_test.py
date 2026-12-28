"""Check that every floated frame contributes to native reftest acceptance."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, diagram, float_diagrams, protocol, reftest


class FloatDiagramTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [dict(parent=p, text="", line=i+1, tag="br" if i == 3 else "div")
                      for i, p in enumerate([-1, 0, 1, 0, 0, 4])]
        frame = {"float": "left", "height": "2px", "width": "4px",
                 "margin-right": "5px", "margin-bottom": "5px",
                 "background-color": "rgb(255, 255, 0)"}
        clear = {"clear": "both", "display": "inline"}
        fixed = {"background-color": "rgb(0, 128, 128)", "height": "6px", "width": "8px"}
        child = {**fixed, "position": "absolute", "align-self": "last baseline"}
        grid = dict(frame, display="grid")
        self.styles = [{}, dict(grid, position="relative"), child, clear, grid, child.copy()]
        golden = {**fixed, "margin-top": "-4px"}
        self.refs = [{}, frame, golden, clear.copy(), frame.copy(), golden.copy()]

    def translate(self):
        return float_diagrams.requests(self.nodes, self.styles, self.nodes, self.refs, "ref.html")

    def test_each_frame_is_a_real_query(self):
        self.assertIn("clear", cascade.PROPERTIES)
        self.assertTrue(float_diagrams.matches(self.nodes, self.styles))
        a, b = self.translate()
        self.assertEqual([a["line"], b["line"]], [2, 5])
        for i, result in enumerate((a, b)):
            self.assertEqual(result["float_tile"], i)
            self.assertNotIn("margin_right", result["context"])
            child = result["children"][0]
            self.assertNotIn("viewport_cb", child)
            self.assertEqual(child.get("cb_y"), -15 if i else None)
            self.assertIn("align-self:last baseline", result["children"][0]["declarations"])
            self.assertEqual(result["expected_rectangles"][-1], [64, 60, 8, 6, 0, 128, 128])
            good = "64 64 4 2 255 255 0 64 60 8 6 0 128 128"
            self.assertEqual(reftest.compare(result, good)["status"], "passed")
            for bad in (good.replace("60", "64"), good + " -100 0 20 20 0 0 0", ""):
                self.assertEqual(reftest.compare(result, bad)["status"], "failed")

    def test_sibling_floats_keep_the_viewport_not_the_tile_origin(self):
        nodes = [dict(self.nodes[k], parent=i-1 if i % 2 else -1)
                 for i, k in enumerate((1, 2, 4, 5))]
        tests, refs = [[styles[k] for k in (1, 2, 4, 5)] for styles in (self.styles, self.refs)]
        _, tile = float_diagrams.requests(nodes, tests, nodes, refs, "ref.html")
        self.assertEqual(tile["context"]["shift_x"], 64)
        child, = tile["children"]
        self.assertEqual([child[k] for k in ("cb_x", "cb_y", "cb_width", "cb_height")],
                         [-17, -8, 800, 600])

    def test_grid_border_is_not_part_of_padding_edge(self):
        nodes = [dict(parent=i-1, line=i+1, tag="div", text="", attrs={}) for i in range(3)]
        box = {"width": "20px", "min-width": "10px", "padding-left": "4px",
               "border-left-style": "solid", "border-left-width": "3px"}
        grid = dict(box, display="grid")
        check = diagram.request(nodes, [grid, grid, box], 0)
        nested, = check["children"]
        for frame in (check["context"], nested):
            self.assertEqual((frame["padding_left"], frame["border_left"]), (4, 3))
            self.assertEqual(frame["min_width"], 17)
        self.assertEqual(nested["children"][0]["padding_left"], 7)

    def test_golden_offsets_are_not_sent_to_native(self):
        requests = self.translate()
        self.refs[2]["margin-top"] = "-3px"
        changed = self.translate()
        self.assertNotEqual(requests[0]["expected_rectangles"], changed[0]["expected_rectangles"])
        self.assertEqual([protocol.request(i, c) for i, c in enumerate(requests)],
                         [protocol.request(i, c) for i, c in enumerate(changed)])

    def test_positioned_overlaps_preserve_paint_order_and_coverage(self):
        self.styles[4]["position"] = "relative"
        self.refs[5]["margin-top"] = "-6px"
        _, tile = self.translate()
        good = "64 64 4 2 255 255 0 64 58 8 6 0 128 128"
        self.assertEqual(reftest.compare(tile, good)["status"], "passed")
        bad = reftest.compare(tile, good + " 64 57 4 1 255 255 255")
        self.assertEqual((bad["status"], bad["matte"], bad["differing_pixels"]),
                         ("failed", "black", 4))

    def test_unsupported_parts_cannot_be_dropped(self):
        for field, index, change in (
                ("refs", 2, {"margin-top": "-1000px"}),
                ("refs", 5, {"margin-top": "-6px"}),  # touches the previous row
                ("refs", 4, {"margin-right": "10px"}),
                ("refs", 3, {"clear": "none"}),
                ("refs", 5, {"background-image": "url(x)"}),
                ("styles", 5, {"top": "10px"}),
                ("styles", 4, {"overflow-x": "hidden"}),
                ("styles", 0, {"position": "relative"}),
                ("nodes", 4, {"text": "x"}),
                ("nodes", 2, {"image": {}}),
                ("nodes", 5, {"parent": 0})):
            with self.subTest(change=change), self.assertRaises(ValueError):
                trial = FloatDiagramTest()
                trial.setUp()
                getattr(trial, field)[index].update(change)
                trial.translate()

    def test_independent_guard_and_no_fallback_to_clipped_rects(self):
        self.assertLessEqual(len(Path(float_diagrams.__file__).read_text().splitlines()), 220)
        self.assertTrue(float_diagrams.contained([[0, 0, 800, 600, 0, 0, 0]]))
        self.assertFalse(float_diagrams.contained([[0, 1, 800, 600, 0, 0, 0]]))

    def test_direct_grid_pairs_require_distinct_native_draws(self):
        nodes = [dict(self.nodes[k], parent=i-1 if i % 2 else -1)
                 for i, k in enumerate((1, 2, 4, 5))]
        self.assertEqual(len(nodes), 4)
        self.styles[4]["position"] = "relative"
        tests = [self.styles[k] for k in (1, 2, 4, 5)]
        refs = [tests[0], dict(tests[1], **{"align-self": "start"})] * 2
        self.assertTrue(float_diagrams.matches(nodes, tests))
        actual = float_diagrams.requests(nodes, tests, nodes, refs, "ref.html")
        self.assertEqual(len(actual), 2)
        for tile in actual:
            self.assertIn("reference_case", tile)
            wire = protocol.request(0, tile)
            self.assertNotEqual(wire, protocol.request(0, tile["reference_case"]))
            result = reftest.compare(tile, "70 65 8 6 3 2 1", [("ok", "70 67 8 6 3 2 1")])
            self.assertEqual(result["differing_pixels"], 32)
            result = reftest.compare(tile, "70 65.5 8 6 3 2 1", [("ok", "70 65 8 6 3 2 1")])
            self.assertEqual((result["comparison_scale"], result["differing_pixels"]), (2, 32))
            result = reftest.compare(tile, "70 65.5 8 6 3 2 1", [("ok", "70 65.5 8 6 3 2 1")])
            self.assertEqual(result["status"], "passed")
        with self.assertRaises(ValueError):
            float_diagrams.requests(nodes, tests, nodes, tests, "ref.html")


if __name__ == "__main__":
    unittest.main()
