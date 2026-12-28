"""Native lane direction, complete alignment frame pairing and overflow checks."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import lanes_alignment as alignment, lanes_alignment_axes as axes
from grid_wpt_support import lanes_alignment_flex as flex, lanes_alignment_paint as paint
from grid_wpt_support import lanes_alignment_padded as padded
from grid_wpt_support import protocol, reftest, viewport


def node(parent, text="", tag="div", **attrs):
    return dict(parent=parent, text=text, tag=tag, attrs=attrs, line=1)


class LanesAlignmentTest(unittest.TestCase):
    def setUp(self):
        self.nodes, self.styles, self.target = [], [], []
        font = {"font-family": "monospace", "line-height": "16px"}
        root = {"display": "grid-lanes", "width": "100px", "height": "50px",
                "grid-template-columns": "60px", "grid-lanes-direction": "column track-reverse",
                "margin-bottom": "8px"}
        leaf = {"background-color": "rgb(1, 2, 3)", "width": "25px", "height": "10px"}
        for value, opposite in (("start", "end"), ("end", "start")):
            self.nodes.extend([node(-1, "alignment: "+value), node(-1), node(len(self.nodes)+1)])
            self.styles.extend([font, root | {"justify-content": "flow-"+value}, leaf])
            self.target.extend([font, root | {"justify-content": opposite}, leaf])
        self.ref = deepcopy(self.nodes)

    def pairs(self):
        return alignment.requests(self.nodes, self.styles, self.ref, self.target, "ref", False,
                                  reftest.build, reftest.caption)

    def test_reversals_forwarded_to_native_and_every_frame_kept(self):
        self.assertTrue(alignment.matches(self.nodes, self.styles))
        first, second = self.pairs()
        self.assertEqual((first["frame_index"], second["frame_index"]), (0, 1))
        self.assertIn("grid-lanes-direction:column track-reverse", first["declarations"])
        self.assertIn("justify-content:flow-start", first["declarations"])
        self.assertIn("justify-content:end", first["reference_case"]["declarations"])
        self.assertIn("justify-content:flow-end", second["declarations"])
        self.assertEqual(first["frame_margins"], (0, 0, 8, 0))
        self.assertTrue(first["alignment_frame"])
        self.assertNotEqual(protocol.request(0, first), protocol.request(0, first["reference_case"]))
        self.assertEqual(first["children"][0]["width"], 25)

    def test_never_drop_different_headings_or_painted_contents(self):
        self.ref[3]["text"] = "different"
        with self.assertRaisesRegex(ValueError, "different alignment"):
            self.pairs()
        self.ref = deepcopy(self.nodes)
        initial = self.target[3]
        for change in ({"margin-top": "-1px"}, {"position": "absolute"},
                       {"background-color": "rgb(1, 2, 3)"}, {"line-height": "12.5px"}):
            self.target[3] = initial | change
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.pairs()
        self.target[3] = initial
        self.ref.pop()
        self.target.pop()
        _, last = self.pairs()
        self.assertEqual(len(last["children"]), 1)
        self.assertEqual(last["reference_case"]["children"], [])

    def test_transparent_unrelated_series_is_not_an_alignment_frame(self):
        nodes = [node(-1), node(0), node(-1), node(2)]
        root = {"display": "grid-lanes", "width": "200px", "margin-bottom": "15px"}
        self.assertFalse(alignment.matches(nodes, [root, {}, root, {}]))

    def test_padded_reverse_overflow_preserves_every_origin_and_glyph(self):
        nodes = [node(-1), node(0, "a"), node(-1), node(2, "b")]
        root = {"display": "grid-lanes", "width": "50px", "height": "20px",
                "margin-bottom": "30px", "grid-template-columns": "50px",
                "grid-lanes-direction": "column fill-reverse", "align-content": "safe start"}
        target = {"display": "grid", "width": "50px", "height": "20px",
                  "margin-bottom": "30px", "grid-template-columns": "50px", "align-content": "end"}
        leaf = {"height": "40px", "width": "20px"}
        pad = {"padding-"+side: "40px" for side in ("left", "top", "right", "bottom")}
        styles = [root | {"wrapper": [{}, pad]}, leaf, root, leaf]
        refs = [target, leaf, target, leaf]
        padding = padded.body_padding(styles)
        self.assertFalse(viewport.origin(styles, diagram=True))
        self.assertEqual(len(pad), 4)

        def pairs():
            return padded.requests(nodes, styles, nodes, refs, "ref", padding, reftest.build, reftest.caption)

        first, second = pairs()
        self.assertEqual(first["alignment_origin"], (48, 48))
        self.assertEqual(second["alignment_origin"], (48, 98))
        self.assertTrue(first["children"][0]["paint_label"])
        self.assertIn("align-content:safe start", first["declarations"])
        self.assertIn("align-content:end", first["reference_case"]["declarations"])
        for change in ({"height": "auto"}, {"width": "80%"}, {"margin-top": "2px"}, {"padding-left": "5%"},
                       {"position": "relative"}):
            refs[0] = target | change
            with self.subTest(change=change), self.assertRaises(ValueError):
                pairs()
        with self.assertRaises(ValueError):
            padded.body_padding([{"wrapper": [{}, pad | {"padding-left": "2.5px"}]}])

    def test_padded_overflow_cannot_be_translated_out_of_view(self):
        case = self.pairs()[0] | {"alignment_origin": (5, 8), "alignment_size": (100, 50)}
        data = "100 50 : -4 -1 6 8 10 40 90"
        for value, status in ((data, "passed"), (data.replace("-4", "-6"), "failed"),
                              (data.replace("50 :", "40 :"), "failed")):
            with self.subTest(value=value):
                result = paint.compare(case, value, [("ok", value)], reftest.compare)
                self.assertEqual(result["status"], status)

    def test_nonshrinking_reverse_reference_preserves_dom_order(self):
        nodes = [node(-1), node(0), node(1, "left"), node(1, "right")]
        root = {"display": "flex", "flex-direction": "column", "height": "80px", "width": "90px"}
        strip = {"display": "flex", "flex-direction": "row-reverse", "align-items": "start",
                 "column-gap": "3px", "height": "40px", "flex-shrink": "0"}
        styles = [root, strip, {"width": "40px"}, {"width": "42px"}]
        resolved = flex.tracks(nodes, styles, False)
        self.assertEqual(resolved[1]["grid-template-columns"], "42px 40px")
        self.assertEqual(resolved[1]["justify-content"], "end")
        self.assertEqual([s["grid-column-start"] for s in resolved[2:]], ["2", "1"])
        self.assertNotIn("grid-column-start", styles[2])
        for i, change in ((1, {"flex-shrink": "1"}), (2, {"width": "55px"}),
                          (1, {"flex-wrap": "wrap"}), (2, {"position": "absolute"})):
            altered = list(styles)
            altered[i] = styles[i] | change
            with self.subTest(change=change), self.assertRaises(ValueError):
                flex.tracks(nodes, altered, False)

    def test_baseline_is_propagated_only_for_the_proven_row_context(self):
        root = {"grid-lanes-direction": "row fill-reverse", "grid-template-rows": "60px",
                "align-items": "last baseline"}
        self.assertEqual(alignment._baseline([node(-1), node(0)], [root, {}])[1]["align-self"],
                         "last baseline")
        with self.assertRaises(ValueError):
            alignment._baseline([node(-1), node(0)], [root, {"align-self": "start"}])

    def test_aliases_survive_canonicalization_and_inline_row_order(self):
        nodes, styles = [], []
        for axis in ("columns", "rows"):
            i = len(nodes)
            nodes.extend([node(-1), node(i, style="align-content: flow-start"), node(i+1, tag="item")])
            styles.extend([{"font-size": "0px", "line-height": "0px"},
                           {"display": "inline-grid-lanes", "grid-template-"+axis: "40px",
                            "width": "70px", "height": "50px", "align-content": "flow-start",
                            "font-size": "0px", "vertical-align": "top"},
                           {"width": "20px", "height": "25px", "background-color": "rgb(1, 2, 3)"}])
        other = deepcopy(nodes)
        for i in (1, 4):
            other[i]["attrs"]["style"] = "align-content: flex-start"
        left, right = axes.requests(nodes, styles, other, styles, "ref", True)
        self.assertIn("align-content:flow-start", left["declarations"])
        self.assertIn("align-content:flex-start", left["reference_case"]["declarations"])
        self.assertTrue(right["context"]["lane_rows"])
        with self.assertRaises(ValueError):
            axes.requests(nodes, styles, nodes, styles, "ref", True)
        other[1]["attrs"]["style"] = "align-content: flex-end"
        with self.assertRaisesRegex(ValueError, "alias"):
            axes.requests(nodes, styles, other, styles, "ref", True)

    def test_complete_overflow_trace_and_size_must_match(self):
        left = self.pairs()[0]
        data = "100 50 : -2 -1 6 8 10 40 90 3 7 2 3 40 10 0"
        result = paint.compare(left, data, [("ok", data)], reftest.compare)
        self.assertEqual(result["status"], "passed")
        self.assertEqual(result["overflow_commands"], 1)
        for changed in (data.replace("-2", "-3"), data.replace("50 :", "45 :"),
                        data.replace("40 10", "50 10"), data.replace("100 ", "99 ")):
            with self.subTest(changed=changed):
                self.assertEqual(paint.compare(left, changed, [("ok", data)], reftest.compare)["status"],
                                 "failed")

    def test_ownership(self):
        for module in (alignment, axes, flex, paint, padded):
            self.assertLessEqual(len(Path(module.__file__).read_text(encoding="utf-8").splitlines()), 145)


if __name__ == "__main__":
    unittest.main()
