"""Grid Lanes intrinsic size requests keep native track and item measurements independent."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import cascade, glyph_paint, inventory, lanes_diagram, lanes_intrinsic, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
SHARED = "grid-lanes/subgrid/grid-lanes-subgridded-to-grid-lanes/track-sizing"
ROOT = {"display": "grid-lanes", "width": "max-content", "grid-template-rows": "60px 120px"}
CHILD = {"display": "grid-lanes", "grid-row-start": "span 2", "grid-template-rows": "subgrid",
         "fit-tolerance": "0px"}
LEAF = {"width": "22px", "background-color": "rgb(12, 34, 56)"}


def node(parent, text=""):
    return dict(tag="div", attrs={}, text=text, line=1, parent=parent)


def nested(*styles):
    nodes = [node(i-1) for i in range(len(styles))]
    return lanes_diagram.request(nodes, styles, 0, True)


class IntrinsicRowsTest(unittest.TestCase):
    def test_column_names_and_nested_standalone_axes(self):
        root = {"display": "grid-lanes", "width": "max-content",
                "grid-template-columns": "[edge] min-content max-content [end]",
                "grid-template-areas": '"a a"'}
        outer = {"display": "grid-lanes", "grid-template-columns": "subgrid [local]",
                 "grid-column-start": "edge", "grid-column-end": "end"}
        child = {"display": "grid", "grid-template-columns": "subgrid", "grid-template-rows": "auto 8px"}
        check = nested(root, outer, child, LEAF | {"grid-column-start": "a"})
        self.assertTrue(check["context"]["lane_nested_columns"])
        self.assertTrue(check["context"]["lane_project"])
        self.assertIn('grid-template-areas:"a a"', check["declarations"])
        a, b, label = protocol.flatten(check["children"])
        self.assertIn("grid-column-start:edge", a["declarations"])
        self.assertIn("subgrid [local]", a["template"])
        self.assertIn("grid-template-rows:auto 8px", b["template"])
        self.assertIn("grid-column-start:a", label["declarations"])
        with self.assertRaises(ValueError):
            nested(root, outer | {"grid-template-rows": "20px"}, LEAF)

    def test_positioned_descendant_uses_nearest_column_container(self):
        root = {"display": "grid-lanes", "grid-template-columns": "10px 20px", "position": "relative"}
        child = {"display": "grid-lanes", "grid-template-columns": "subgrid", "height": "20px"}
        leaf = {"position": "absolute", "left": "0px", "right": "0px", "top": "2px", "height": "10px",
                "grid-column-start": "2", "grid-column-end": "-1"}
        for local in (False, True):
            style = child | ({"position": "relative"} if local else {})
            owner, item = protocol.flatten(nested(root, style, leaf)["children"])
            self.assertEqual((owner["lane_local_abs"], owner["lane_outer_abs"]), (local, not local))
            self.assertTrue(item["absolute"])
            self.assertIn("grid-column-end:-1", item["declarations"])
            target = lanes_diagram.match_request([node(-1), node(0), node(1)],
                [dict(root, display="grid"), dict(style, display="grid"), leaf], 0, True)
            self.assertEqual(len(target["children"]), 1 if local else 2)
        for change in ({"bottom": "2px"}, {"left": "5px"}, {"height": "100%"}):
            with self.assertRaises(ValueError):
                nested(root, child, leaf | change)
        with self.assertRaises(ValueError):
            nested({k: v for k, v in root.items() if k != "position"}, child, leaf)

    def test_ch_width_uses_native_monospace_not_cssom_pixels(self):
        font = {"font-family": "monospace", "font-size": "12px", "line-height": "12px"}
        parent = font | {"display": "inline-grid-lanes", "grid-template-rows": "50px"}
        child = font | {"display": "grid", "grid-template-rows": "subgrid",
                        "grid-template-columns": "2ch 3ch", "native-columns-ch": True}
        leaf = font | {"width": "31px", "native-width-ch": 3}
        nodes = [node(-1), node(0), node(1, "abc")]
        test = lanes_diagram.request(nodes, [parent, child, leaf], 0, True)
        match = lanes_diagram.match_request(nodes, [dict(parent, display="inline-grid"),
            child, dict(leaf, width="27px")], 0, True)
        for request in (test, match):
            self.assertTrue(request["context"]["lane_native_ch"])
            box, label = protocol.flatten(request["children"])
            self.assertIn("grid-template-columns:2ch 3ch", box["template"])
            self.assertNotIn("width", label)
            self.assertEqual(label["lane_ch_width"], 3)
        self.assertEqual(leaf["width"], "31px")
        for change in ({"font-size": "11px"}, {"font-family": "Arial"}, {"native-width-ch": 0}):
            with self.assertRaises(ValueError):
                lanes_diagram.request(nodes, [parent, child, leaf | change], 0, True)

    def test_uniform_baseline_requests_keep_the_original_alignment(self):
        font = {"font-family": "monospace", "line-height": "16px"}
        root = font | ROOT | {"width": "180px", "grid-lanes-direction": "row fill-reverse"}
        leaf = font | {"width": "min-content", "align-self": "last baseline"}
        nodes = [node(-1), node(0, "two words")]
        check = lanes_diagram.request(nodes, [root, leaf], 0, False)
        self.assertTrue(check["context"]["lane_label_baselines"])
        self.assertTrue(check["context"]["lane_flow"])
        self.assertIn("align-self:last baseline", check["children"][0]["declarations"])
        with self.assertRaises(ValueError):
            lanes_diagram.request(nodes, [root, leaf | {"padding-top": "5px"}], 0, False)
        ref = [font | {"display": "flex", "height": "min-content", "flex-direction": "column"},
               font | {"display": "flex", "height": "40px", "flex-direction": "row-reverse", "flex-shrink": "0"},
               leaf, leaf]
        nodes = [node(-1), node(0), node(1, "A"), node(1, "B")]
        clean = lanes_intrinsic.baseline_reference(nodes, ref, 0)
        self.assertEqual(ref[0]["display"], "flex")
        self.assertEqual(clean[1]["justify-content"], "end")
        self.assertEqual([s["grid-row-start"] for s in clean[2:]], ["1", "1"])
        self.assertEqual([s["grid-column-start"] for s in clean[2:]], ["2", "1"])
        ref[1]["flex-shrink"] = "1"
        with self.assertRaises(ValueError):
            lanes_intrinsic.baseline_reference(nodes, ref, 0)

    def test_exact_horizontal_eighth_cells_require_all_ink(self):
        request = dict(kind="reftest", declarations="display:grid", context={},
                       children=[glyph_paint.label("1", {})])
        check = dict(request, declarations="display:grid-lanes", reference_case=request)
        stream = "0.125 1 3.375 2 0 0 255 G 31 1 1 2 2 1 255 0 0 80ff"
        refs = [("ok", stream)]
        same = reftest.compare(check, stream, refs)
        self.assertEqual(same["status"], "passed")
        self.assertIn("1/8-pixel", same["comparison"])
        edge = reftest.compare(check, stream.replace("3.375", "3.25"), refs)
        self.assertEqual(edge["differing_eighth_pixel_cells"], 2)
        self.assertEqual(edge["first_difference"]["x"], 3.375)
        mask = reftest.compare(check, stream.replace("80ff", "00ff"), refs)
        self.assertEqual(mask["differing_eighth_pixel_cells"], 8)
        for unsupported in (stream.replace("0.125", "0.124"), stream.replace("3.375 2", "3.375 2.5")):
            self.assertEqual(reftest.compare(check, unsupported, refs)["status"], "unsupported")

    def test_inline_keyword_does_not_override_items(self):
        for value in ("min-content", "max-content"):
            root = dict(ROOT, width=value, height="min-content")
            styles = [root, {"width": "min-content", "font-family": "Ahem",
                             "font-size": "10px", "line-height": "10px"}]
            check = lanes_diagram.request([node(-1), node(0, "AAA B")], styles, 0, True)
            self.assertTrue(check["context"]["lane_intrinsic"])
            self.assertTrue(check["context"]["lane_flow"])
            self.assertNotIn("width", check["context"])
            self.assertIn("inline-size:" + value, check["declarations"])
            self.assertIn("block-size:min-content", check["declarations"])
            box, = check["children"]
            self.assertIn("width:min-content", box["declarations"])
            self.assertEqual((box["min_content"], box["max_content"]), (30, 50))

    def test_inheritance_and_projection_are_not_fixed_widths(self):
        root = dict(ROOT, **{"grid-template-rows": "min-content minmax(40px, max-content)"})
        ordinary = dict(CHILD, display="grid", **{"grid-template-columns": "auto 10px"})
        check = nested(root, CHILD, CHILD, ordinary, LEAF)
        self.assertTrue(check["context"]["lane_nested_rows"])
        self.assertTrue(check["context"]["lane_project"])
        a, b, c, d = protocol.flatten(check["children"])
        for box in (a, b):
            self.assertNotIn("width", box)
            self.assertTrue(box["lane_inherited"])
            self.assertIn("fit-tolerance:0px", box["template"])
        self.assertNotIn("lane_inherited", c)
        self.assertIn("grid-template-columns:auto 10px", c["template"])
        self.assertEqual(d["width"], 22)

    def test_late_percentage_and_aspect_ratio_bases(self):
        margin = dict(CHILD, **{"margin-top": "15%"})
        check = nested(ROOT, CHILD, margin, dict(LEAF, height="100%"))
        _, box, leaf = protocol.flatten(check["children"])
        self.assertIn("margin-top:15%", box["declarations"])
        self.assertNotIn("margin_top", box)
        self.assertEqual(leaf["height_percent"], 100)
        shape = {"aspect-ratio": "3 / 2", "min-width": "0px", "min-height": "0px"}
        _, leaf = protocol.flatten(nested(ROOT, CHILD, shape)["children"])
        self.assertNotIn("width", leaf)
        self.assertIn("aspect-ratio:3 / 2", leaf["declarations"])
        for change in ({"min-width": "20px"}, {"height": "100%"}, {"aspect-ratio": "1 / 0"}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                nested(ROOT, CHILD, shape | change)

    def test_unsupported_constraints_cannot_be_discarded(self):
        for key, value in (("width", "fit-content"), ("min-width", "30px"), ("height", "30%"),
                           ("grid-template-rows", "40% 1fr"), ("grid-template-columns", "12px")):
            with self.subTest(key=key), self.assertRaises(ValueError):
                nested(ROOT | {key: value}, CHILD, LEAF)
        for key, value in (("height", "15px"), ("margin-top", "auto"), ("margin-left", "10%"),
                           ("padding-left", "10%"), ("grid-template-rows", "60px")):
            with self.subTest(key=key), self.assertRaises(ValueError):
                nested(ROOT, CHILD | {key: value}, LEAF)
        for leaf in ({"width": "50%"}, dict(LEAF, height="45%"), dict(LEAF, opacity=".1")):
            with self.subTest(leaf=leaf), self.assertRaises(ValueError):
                nested(ROOT, CHILD, leaf)

    def test_unconstrained_text_reference_line_requires_no_shrink(self):
        nodes = [node(-1), node(0), node(1, "two words"), node(1, "short")]
        for kw in ("min-content", "max-content"):
            css = [{"display": "grid", "width": kw}, {"display": "flex", "width": kw},
                   {"width": kw}, {"width": kw}]
            if kw == "max-content":
                del css[2]["width"]
            saved = deepcopy(css)
            request = lanes_diagram.match_request(nodes, css, 0, True)
            self.assertEqual(saved, css)
            self.assertNotIn("grid_profile", request["context"])
            line, = request["children"]
            self.assertIn(f"grid-template-columns:{kw} {kw}", line["template"])
            for change in ({"width": "10px"}, {"max-width": "20px"}, {"flex-wrap": "wrap"}):
                with self.subTest(change=change), self.assertRaises(ValueError):
                    lanes_diagram.match_request(nodes, [css[0], css[1] | change, *css[2:]], 0, True)

    @unittest.skipUnless((GRID / SHARED).exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_independent_pinned_projection_and_margin_requests(self):
        names = [SHARED + "/" + name + ".html" for name in
                 ("row-auto-placed-subgrid-standalone-columns-005", "row-subgrid-with-margin-001")]
        files = inventory.inventory(GRID, names)
        refs = [f["references"][0] for f in files.values()]
        cases = reftest.collect(GRID, inventory.inventory(GRID, names + refs), names, cascade.browser_path())
        for i, name in enumerate(names):
            with self.subTest(source=name):
                check, = cases[name]
                self.assertEqual(check["kind"], "reftest")
                self.assertEqual(bool(check["context"].get("lane_project")), i == 0)
                target = check["reference_case"]
                self.assertNotIn("lane_project", target["context"])
                wire = protocol.request(0, check)
                self.assertNotEqual(wire, protocol.request(0, target))
                target["declarations"] = "grid-template-rows:900px"
                target["children"].clear()
                self.assertEqual(wire, protocol.request(0, check))


if __name__ == "__main__":
    unittest.main()
