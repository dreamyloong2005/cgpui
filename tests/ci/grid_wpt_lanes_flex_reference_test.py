"""Reference-only Flex lowering: layout inputs must survive translation."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, lanes_diagram, lanes_flex_reference, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
REVERSE = GRID / "grid-lanes/tentative/item-placement"


def node(parent, text=""):
    return dict(tag="div", attrs={}, text=text, line=1, parent=parent)


def translate(nodes, styles):
    before = deepcopy((nodes, styles))
    result = lanes_diagram.match_request(nodes, styles, 0, True)
    if (nodes, styles) != before:
        raise AssertionError("reference conversion modified cascade data")
    return result


class LaneFlexReferenceTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [node(-1), node(0), node(1, "1"), node(1), node(1, "2")]
        self.css = [
            {"display": "grid", "grid-template-columns": "205px", "grid-template-rows": "80px"},
            {"display": "flex", "column-gap": "5px"},
            {"width": "70px", "color": "rgb(255, 255, 255)"},
            {"flex-grow": "1"},
            {"width": "50px", "background-color": "rgb(220, 10, 20)"},
        ]

    def test_spacer_and_glyphs_are_measured_in_separate_native_tree(self):
        result = translate(self.nodes, self.css)
        self.assertEqual(result["kind"], "reftest")
        self.assertNotIn("grid_profile", result["context"])
        self.assertNotIn("expected_rectangles", result)
        track, = result["children"]
        self.assertIn("grid-template-columns:70px minmax(max-content, 1fr) 50px", track["template"])
        self.assertIn("column-gap:5px", track["template"])
        left, spacer, right = track["children"]
        self.assertEqual((left["text_char_0"], right["text_char_0"]), (49, 50))
        self.assertEqual((left["ink_r"], right["fill_r"]), (255, 220))
        self.assertNotIn("width", spacer)
        self.css[0]["grid-template-columns"] = "206px"
        self.assertNotEqual(protocol.request(0, result), protocol.request(0, translate(self.nodes, self.css)))

    def test_nested_centered_wrapper_keeps_own_content_size(self):
        self.css[0] = {"display": "grid", "grid-template-columns": "repeat(3, 80px)"}
        self.css[1] = {"display": "flex", "flex-direction": "column", "row-gap": "5px"}
        self.css[2] = {"height": "70px"}
        self.css[3].update({"display": "flex", "flex-direction": "column", "justify-content": "center"})
        self.nodes.insert(4, node(3, "3"))
        self.css.insert(4, {"height": "40px"})
        outer, = translate(self.nodes, self.css)["children"]
        self.assertIn("grid-template-rows:70px minmax(max-content, 1fr) max-content", outer["template"])
        inner = outer["children"][1]
        self.assertIn("align-content:center", inner["template"])
        self.assertEqual(inner["children"][0]["height"], 40)

    def test_reverse_uses_reversed_track_lines_but_same_paint_order(self):
        self.css[1]["flex-direction"] = "row-reverse"
        track, = translate(self.nodes, self.css)["children"]
        self.assertIn("grid-template-columns:50px minmax(max-content, 1fr) 70px", track["template"])
        self.assertIn("justify-content:end", track["template"])
        first, _, last = track["children"]
        self.assertEqual((first["text_char_0"], last["text_char_0"]), (49, 50))
        self.assertIn("grid-column-start:3", first["declarations"])
        self.assertIn("grid-column-start:1", last["declarations"])

    def test_unmeasured_growing_label_needs_intrinsic_room(self):
        self.nodes[3]["text"] = "a"
        with self.assertRaisesRegex(ValueError, "shrinking"):
            translate(self.nodes, self.css)
        self.css[0]["grid-template-columns"] = "max-content"
        host, = translate(self.nodes, self.css)["children"]
        self.assertTrue(host["children"][1]["paint_label"])

    def test_growing_word_keeps_native_measurement_and_a_fail_closed_width_bound(self):
        self.nodes[3]["text"] = "abc"
        self.css[3].update({"font-family": "monospace", "line-height": "14px"})
        host, = translate(self.nodes, self.css)["children"]
        label = host["children"][1]
        self.assertTrue(label["paint_label"])
        self.assertEqual(label["flex_available_width"], 75)
        self.assertNotIn("width", label)
        self.assertNotIn("max_content", label)
        for index, change in ((0, {"grid-template-columns": "130px"}),
                              (0, {"justify-items": "center"}), (1, {"justify-self": "end"}),
                              (3, {"aspect-ratio": "2 / 1"}), (3, {"flex-grow": "0"})):
            css = deepcopy(self.css)
            css[index].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                translate(self.nodes, css)

    def test_intrinsic_flex_column_measures_wrapped_words_after_cross_axis_sizing(self):
        nodes = [node(-1), node(0), node(1, "a short line"), node(1, "a longer line")]
        css = [{"display": "grid", "grid-template-columns": "repeat(2, 100px)",
                "align-items": "start", "justify-items": "center"},
               {"display": "flex", "flex-direction": "column", "align-items": "center"},
               {"width": "40px"}, {}]
        track, = translate(nodes, css)["children"]
        self.assertIn("grid-template-rows:max-content max-content", track["template"])
        self.assertIn("justify-items:center", track["template"])
        self.assertEqual(track["children"][0]["width"], 40)
        for child in track["children"]:
            self.assertTrue(child["paint_label"])
            self.assertNotIn("height", child)
        for index, change in ((0, {"height": "10px"}), (1, {"flex-direction": "row"}),
                              (1, {"height": "5px"}), (2, {"flex-grow": "1"})):
            altered = deepcopy(css)
            altered[index].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                translate(nodes, altered)

    def test_auto_placed_flex_columns_are_bounded_only_in_a_proven_leading_row(self):
        nodes = [node(-1), node(0), node(1, "a"), node(0), node(3, "b"), node(0)]
        css = [{"display": "grid", "grid-template-columns": "repeat(2, 60px)",
                "grid-template-rows": "80px auto"},
               {"display": "flex", "flex-direction": "column"}, {"height": "80px"},
               {"display": "flex", "flex-direction": "column"},
               {"font-family": "monospace", "line-height": "16px", "flex-grow": "1"},
               {"grid-column-start": "span 2", "height": "20px"}]
        first, second, _ = translate(nodes, css)["children"]
        self.assertNotIn("grid-row-start", first["declarations"])
        label, = second["children"]
        self.assertEqual(label["line_height"], 16)
        self.assertNotIn("height", label)
        self.assertNotIn("flex_available_width", label)
        for index, change in ((0, {"grid-template-rows": "79px auto"}),
                              (0, {"grid-auto-flow": "column"}), (0, {"align-items": "end"}),
                              (4, {"line-height": "81px"}), (5, {"order": "-1"}),
                              (5, {"grid-row-start": "1"}), (5, {"grid-column-start": "3"})):
            altered = deepcopy(css)
            altered[index].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                translate(nodes, altered)

    def test_signed_advance_and_z_order_are_independent(self):
        # The second item has negative outer size: it moves the third
        # item backwards even though the second border box remains 10px.
        self.css[2].update({"margin-left": "3px", "z-index": "0"})
        self.css[3] = {"width": "10px", "margin-right": "-30px", "z-index": "2"}
        self.css[4]["margin-left"] = "-2px"
        result = translate(self.nodes, self.css)
        track, = result["children"]
        self.assertIn("grid-template-columns:111.0px", track["template"])
        self.assertNotIn("column-gap", track["template"])
        a, b, c = track["children"]
        self.assertIn("left:3.0px", a["declarations"])
        self.assertIn("left:78.0px", b["declarations"])
        self.assertIn("left:61.0px", c["declarations"])
        self.assertEqual((a["z"], b["z"], b["width"]), (0, 2, 10))
        self.assertTrue(a["stack_level_zero"])
        self.assertNotIn("stack_level_zero", c)
        self.css[3]["z-index"] = "0"
        self.assertNotEqual(protocol.request(0, result), protocol.request(0, translate(self.nodes, self.css)))

    def test_reverse_stretched_line_may_extend_past_parent(self):
        self.css[:2] = [{"display": "grid", "grid-template-columns": "repeat(1, 50px)", "height": "90px"},
                        {"display": "flex", "flex-direction": "column-reverse", "row-gap": "10px",
                         "margin-top": "-20px"}]
        self.css[2:] = [{"height": "40px"}, {"height": "45px", "width": "110px"},
                        {"height": "10px", "margin-bottom": "-5px"}]
        line, = translate(self.nodes, self.css)["children"]
        self.assertEqual(line["margin_top"], -20)
        self.assertIn("align-content:end", line["template"])
        self.assertIn("grid-template-columns:minmax(0px,1fr)", line["template"])
        self.assertIn("top:70.0px", line["children"][0]["declarations"])
        self.assertIn("top:15.0px", line["children"][1]["declarations"])
        self.assertEqual(line["children"][1]["width"], 110)
        self.css[0]["height"] = "89px"
        with self.assertRaises(ValueError):
            translate(self.nodes, self.css)

    def test_shared_auto_column_accounts_for_cross_margins(self):
        self.css[0] = {"display": "grid", "grid-template-rows": "100px", "width": "130px",
                       "align-items": "start", "grid-auto-flow": "dense"}
        self.css[1]["align-items"] = "flow-start"
        self.css[2].update({"margin-bottom": "10px", "grid-row-start": "4"})
        track, = translate(self.nodes, self.css)["children"]
        self.assertIn("align-items:start", track["template"])
        self.assertEqual(track["children"][0]["margin_bottom"], 10)
        self.assertIn("grid-row-start:1", track["children"][0]["declarations"])
        for change in ({"width": "129px"}, {"justify-items": "center"}, {"grid-auto-columns": "25px"}):
            css = deepcopy(self.css)
            css[0].update(change)
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "shrinking"):
                translate(self.nodes, css)

    def test_signed_constraints_fail_closed(self):
        self.css[3] = {"width": "10px", "margin-left": "-8px"}
        for change in ({"margin-left": "auto"}, {"margin-right": "2%"}, {"margin-top": "-1px"},
                       {"flex-grow": "1"}, {"margin-left": "-200px"}, {"max-width": "9px"}):
            css = deepcopy(self.css)
            css[3].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                translate(self.nodes, css)
        self.css[3].pop("width")
        with self.assertRaises(ValueError):
            translate(self.nodes, self.css)

    @unittest.skipUnless(REVERSE.exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_fill_reverse_references_retain_all_labels_and_signed_margins(self):
        paths = [REVERSE / f"{direction}-fill-reverse-{suffix}-ref.html"
                 for direction in ("column", "row") for suffix in
                 ("definite-size-001", "definite-size-002", "indefinite-size-001")]
        sources = [dict(reftest.source(path, GRID), lanes=True) for path in paths]
        styles = cascade.computed_styles(sources, cascade.browser_path())
        for path, source, css in zip(paths, sources, styles, strict=True):
            with self.subTest(reference=path.name):
                first, = [i for i, s in enumerate(css) if s.get("display") == "grid"]
                request = lanes_flex_reference.request(source["nodes"], css, first, False)
                self.assertNotIn("grid_profile", request["context"])
                a, b, c = request["children"]
                self.assertEqual(sum(item["paint_label"] for line in (a, b, c) for item in line["children"]), 12)
                column = path.name.startswith("column")
                low, main = ("top", "height") if column else ("left", "width")
                self.assertEqual(b["children"][-1]["z"], 1)
                self.assertEqual(b["children"][-1][main], 15)
                self.assertIn(f"{low}:-100.0px", b["children"][-2]["declarations"])
                self.assertEqual(a.get("margin_" + low, 0), -40 if "002" in path.name else 0)

    def test_reject_wrap_shrink_percent_and_competing_grow(self):
        for i, change in ((0, {"grid-template-columns": "129px"}), (1, {"flex-wrap": "wrap"}),
                          (1, {"width": "120px"}), (2, {"width": "20%"}),
                          (2, {"flex-basis": "1px"}), (2, {"position": "absolute"}),
                          (3, {"flex-grow": "2"}), (4, {"flex-grow": "1"})):
            with self.subTest(change=change):
                styles = deepcopy(self.css)
                styles[i].update(change)
                with self.assertRaises(ValueError):
                    translate(self.nodes, styles)
        self.css[4].pop("width")
        self.css[4]["flex-grow"] = "1"
        with self.assertRaisesRegex(ValueError, "multiple growing"):
            translate(self.nodes, self.css)

    def test_actual_lanes_cannot_enter_reference_converter(self):
        self.css[0]["display"] = "grid-lanes"
        self.assertFalse(lanes_flex_reference.matches(self.nodes, self.css, 0))
        with self.assertRaises(ValueError):
            lanes_flex_reference.request(self.nodes, self.css, 0, True)

    def test_mixed_tracks_require_a_definite_span_with_enough_room(self):
        self.css[0]["grid-template-columns"] = "30px 100px 1fr"
        self.css[1].update({"grid-column-start": "1", "grid-column-end": "span 2"})
        track, = translate(self.nodes, self.css)["children"]
        self.assertIn("grid-column-end:span 2", track["declarations"])
        self.css[1].pop("grid-column-end")
        with self.assertRaisesRegex(ValueError, "shrinking"):
            translate(self.nodes, self.css)
        self.css[0]["grid-template-columns"] = "repeat(2, 205px)"
        self.css[1]["grid-column-start"] = "3"
        with self.assertRaisesRegex(ValueError, "shrinking"):
            translate(self.nodes, self.css)


if __name__ == "__main__":
    unittest.main()
