"""Grid Level 3 fixtures must invoke native lanes and independent painted matches."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, inventory, lanes_diagram, lanes_frames, protocol, reftest


def tree():
    return [dict(tag="div", text="", parent=parent, line=1) for parent in (-1, 0)]


def lane(**extra):
    return {"display": "grid-lanes", "width": "500px",
            "grid-template-columns": "5% repeat(3, 10px 15%)", "grid-template-rows": "100px 100px",
            "fit-tolerance": "0px", "column-gap": "10px", **extra}


def child(**extra):
    return {"background-color": "rgb(1, 2, 3)", "width": "100%", "height": "50px", **extra}


def pair():
    return reftest.build(tree(), [lane(), child()], tree(), [dict(lane(), display="grid"),
                         child(transform="translate(0px, -40px)")], "ref.html", lanes=True)


class LanesPaintTest(unittest.TestCase):
    def test_frame_does_not_force_intrinsic_subgrid_width(self):
        nodes = tree() + [dict(tag="div", parent=1, text="X X", attrs={}, line=3)]
        frame = {"selected": False, "width": "117px", "height": "80px",
                 "background-color": "rgb(255, 0, 0)"}
        root = {"display": "grid-lanes", "width": "min-content"}
        shared = {"display": "grid", "height": "40px", "grid-template-columns": "subgrid",
                  "grid-template-rows": "repeat(2, 1fr)", "font-family": "Ahem",
                  "font-size": "20px", "line-height": "20px", "color": "rgba(0, 0, 0, 0)"}
        check, layers = lanes_frames.request(nodes, [frame, root, shared], 0, False)
        self.assertEqual(layers, [[0, 0, 117, 80, 255, 0, 0]])
        self.assertNotIn("width", check["context"])
        self.assertTrue(check["context"]["lane_intrinsic"])
        self.assertEqual(check["children"][0]["height"], 40)
        self.assertEqual(check["children"][0]["children"][0]["word_1"], 20)
        nodes[-1]["parent"] = 2
        with self.assertRaisesRegex(ValueError, "parent"):
            lanes_frames.request(nodes, [frame, root, shared], 0, False)

    def test_distinct_requests_and_post_layout_translation(self):
        check = pair()
        target = check["reference_case"]
        self.assertEqual(check["context"]["grid_profile"], 1)
        self.assertFalse(check["context"]["lane_rows"])  # both templates => columns
        self.assertIn("fit-tolerance:0px", check["declarations"])
        self.assertIn("grid-template-columns:5% repeat(3, 10px 15%)", check["declarations"])
        self.assertEqual(check["children"][0]["width_percent"], 100)
        self.assertNotIn("grid_profile", target["context"])
        self.assertNotIn("translate_y", check["children"][0])
        self.assertTrue(target["children"][0]["stack_level_zero"])
        self.assertEqual(target["children"][0]["translate_y"], -40)
        query = protocol.request(0, check)
        target["children"][0]["translate_y"] = 70
        self.assertEqual(protocol.request(0, check), query)
        with self.assertRaisesRegex(ValueError, "indistinguishable"):
            reftest.build(tree(), [lane(), child()], tree(), [lane(), child()], "ref", lanes=True)

    def test_orientation_tolerance_dense_and_implicit_rows(self):
        styles = [{"display": "grid-lanes", "grid-template-rows": "auto auto",
                   "grid-lanes-pack": "dense", "font-size": "20px"},
                  child(order="-2", **{"grid-row-start": "span 2"})]
        check = lanes_diagram.request(tree(), [styles[0], dict(styles[1], width="50px")], 0, False)
        context = check["context"]
        for key in ("lane_rows", "lane_intrinsic"):
            self.assertTrue(context[key])
        self.assertIn("grid-lanes-pack:dense", check["declarations"])
        self.assertIn("fit-tolerance:normal", check["declarations"])
        self.assertEqual(context["em"], 20)
        self.assertIn("order:-2", check["children"][0]["declarations"])
        self.assertIn("grid-row-start:span 2", check["children"][0]["declarations"])
        style = lane(**{"grid-lanes-direction": "row track-reverse", "height": "80px",
                        "fit-tolerance": "25%"})
        check = lanes_diagram.request(tree(), [style, child(width="40px")], 0, False)
        self.assertIn("grid-lanes-direction:row track-reverse", check["declarations"])
        self.assertIn("fit-tolerance:25%", check["declarations"])
        self.assertNotIn("lane_tolerance", check["context"])
        style["grid-lanes-direction"] = "column fill-reverse"
        check = lanes_diagram.request(tree(), [style, child()], 0, False)
        self.assertIn("grid-lanes-direction:column fill-reverse", check["declarations"])

    def test_exact_fractional_commands_need_visible_independent_reference(self):
        check = pair()
        stream = "0 0 22 7.5 1 2 3"
        same = reftest.compare(check, stream, [("ok", stream)])
        self.assertEqual(same["status"], "passed")
        self.assertEqual(same["comparison"], "identical native paint commands")
        for value in ("0 0 22 7.5 255 255 255", "810 0 22 7.5 1 2 3"):
            self.assertNotEqual(reftest.compare(check, value, [("ok", value)])["status"], "passed")
        other = "0 0 21 7.5 1 2 3"
        self.assertNotEqual(reftest.compare(check, stream, [("ok", other)])["status"], "passed")
        self.assertEqual(reftest.compare(check, "0 0 21 8 1 2 3", [("ok", "0 0 20 8 1 2 3")])
                         ["differing_pixels"], 8)

    def test_border_does_not_hide_different_fractional_native_commands(self):
        check = pair()
        for row in (check, check["reference_case"]):
            row["context"].update(border_top=1, stroke_r=1, stroke_g=2, stroke_b=3)
        stroke, fill = "0 0 20 1 1 2 3", "0 1 20 9.5 12 14 15"
        stream = stroke+" "+fill
        same = reftest.compare(check, stream, [("ok", stream)])
        self.assertEqual(same["comparison"], "identical native paint commands")
        for other in (fill+" "+stroke, stream.replace("9.5", "9.5001"), stream[:-1]+"6"):
            self.assertEqual(reftest.compare(check, stream, [("ok", other)])["status"], "unsupported")
        with self.assertRaisesRegex(ValueError, "RGB"):
            bad = stream+" 1 2 3 4 5 6 257"
            reftest.compare(check, bad, [("ok", bad)])
        copied = check | {"reference_case": check}
        self.assertEqual(reftest.compare(copied, stream, [("ok", stream)])["status"], "unsupported")

    def test_half_pixel_cells_preserve_order_and_never_round(self):
        row = pair()
        a = "0 0 5.5 5 20 30 40"
        b = "5.5 0 4 5 20 10 30"
        def swap(layer):
            return reftest.compare(row, a+" "+layer, [("ok", layer+" "+a)])
        self.assertEqual(swap(b)["comparison"], "exact half-pixel solid cells")
        self.assertNotEqual(swap(b.replace("5.5", "5.0"))["status"], "passed")
        self.assertNotEqual(swap(b.replace("5.5", "5.50001"))["status"], "passed")

    def test_unsampled_solid_edges_require_complete_identical_masks(self):
        row = pair()
        for r in (row, row["reference_case"]):
            r["children"][0].update(paint_label=True, text_char_0=65)
        stream = ("0 0 10.5 21.28125 20 30 40 0 0 2 2 1 1 1 0 2 2 2 2 2 2 "
                  "0 4 2 2 3 3 3 G 41 1 0 1 1 1 0 0 0 ff")
        same = reftest.compare(row, stream, [("ok", stream)])
        self.assertEqual(same["comparison"], "identical native glyph masks and solid commands")
        for a, b in ((stream, stream[:-2]+"ee"), (stream[:-2]+"00",)*2, (stream[:-2],)*2,
                     (stream.replace("G 41", "G 42"),)*2, (stream.replace("G 41 1", "G 41 2"),)*2):
            self.assertNotEqual(reftest.compare(row, a, [("ok", b)])["status"], "passed")

    def test_ahem_and_image_annotations_are_intrinsic_inputs(self):
        nodes = tree()
        nodes[1]["text"] = "Number 12"
        style = child(**{"font-size": "15px", "font-family": "Ahem", "line-height": "15px"})
        box = lanes_diagram.request(nodes, [lane(), style], 0, False)["children"][0]
        self.assertEqual((box["min_content"], box["max_content"]), (90, 135))
        self.assertNotIn("offset", box)
        nodes[1].update(tag="img", text="", image={"image_width": 7, "image_height": 3,
                        "image_r": 4, "image_g": 3, "image_b": 2})
        style = {"width": "100%", "overflow-x": "clip", "overflow-y": "clip",
                 "aspect-ratio": "auto 7 / 3", "min-width": "10px"}
        box = lanes_diagram.request(nodes, [lane(), style], 0, False)["children"][0]
        self.assertEqual((box["image_width"], box["min_width"]), (7, 10))
        style["aspect-ratio"] = "1 / 1"
        with self.assertRaisesRegex(ValueError, "image"):
            lanes_diagram.request(nodes, [lane(), style], 0, False)

    def test_legacy_column_flow_needs_an_independent_row_axis(self):
        root = lane(**{"grid-lanes-direction": "row", "grid-auto-flow": "column"})
        row = lanes_diagram.request(tree(), [root, child(width="10px")], 0, False)
        self.assertTrue(row["context"]["lane_rows"])
        self.assertIn("grid-auto-flow:column", row["declarations"])
        root["grid-lanes-direction"] = "column"
        with self.assertRaisesRegex(ValueError, "auto-flow"):
            lanes_diagram.request(tree(), [root, child()], 0, False)

    def test_unsupported_inputs_cannot_fall_back_to_grid(self):
        for style in (lane(display="grid"), lane(**{"overflow-x": "hidden"}),
                      lane(**{"grid-lanes-direction": "normal fill-reverse"}), lane(transform="none")):
            with self.subTest(style=style), self.assertRaises(ValueError):
                lanes_diagram.request(tree(), [style, child()], 0, False)
        for style in (child(position="absolute"), child(opacity=".4"), child(height="10%")):
            with self.assertRaises(ValueError):
                lanes_diagram.request(tree(), [lane(), style], 0, False)
        for move in ("scale(2)", "translate(10%, 0px)", "rotate(1deg)", "translate(1px) scale(2)"):
            with self.assertRaisesRegex(ValueError, "translated"):
                lanes_diagram.match_request(tree(), [dict(lane(), display="grid"),
                                                      child(transform=move)], 0, False)
        with self.assertRaisesRegex(ValueError, "reversal"):
            lanes_diagram.verify_css(dict(css="x { grid-auto-flow:row-reverse; }", nodes=[]))

    def test_item_minimum_includes_edges_and_rejects_unknown_basis(self):
        style = {"min-width": "12px", "min-height": "0px", "padding-left": "5px"}
        box = lanes_diagram.request(tree(), [lane(), style], 0, False)["children"][0]
        self.assertEqual((box["min_width"], box["min_height"]), (17, 0))
        for value in ("30%", "min-content"):
            with self.assertRaisesRegex(ValueError, "minimum"):
                lanes_diagram.request(tree(), [lane(), {"min-height": value}], 0, False)

    def test_orthogonal_child_shares_physical_grid_axis(self):
        nodes = tree() + [dict(tag="c", attrs={}, text="", parent=1, line=3)]
        parent = {"display": "grid-lanes", "grid-template-columns": "40px 60px"}
        child = {"display": "grid", "grid-template-rows": "subgrid",
                 "writing-mode": "vertical-rl", "grid-column-start": "span 2"}
        leaf = {"width": "20px", "background-color": "rgb(40, 50, 60)"}
        check = lanes_diagram.request(nodes, [parent, child, leaf], 0, True)
        self.assertIn("grid-template-rows:subgrid", check["children"][0]["template"])
        self.assertIn("writing-mode:vertical-rl", check["children"][0]["template"])
        self.assertEqual(check["children"][0]["children"][0]["fill_r"], 40)
        child["grid-template-columns"] = child.pop("grid-template-rows")
        with self.assertRaisesRegex(ValueError, "sharing"):
            lanes_diagram.request(nodes, [parent, child, leaf], 0, True)

    def test_single_inline_lane_with_nested_shared_axis(self):
        parent = {"display": "inline-grid-lanes", "grid-template-columns": "auto 200px"}
        shared = {"display": "grid", "grid-template-columns": "subgrid",
                  "grid-column-start": "span 2", "column-gap": "100px"}
        nodes = tree() + [dict(tag="span", parent=1, line=3, text="a")]
        item = child(width="100px", **{"font-family": "Ahem", "line-height": "16px"})
        c = lanes_diagram.request(nodes, [parent, shared, item], 0, True)
        self.assertTrue(c["context"]["lane_intrinsic"])
        self.assertNotIn("width", c["context"])
        self.assertIn("subgrid", c["children"][0]["template"])
        self.assertEqual(c["children"][0]["children"][0]["min_content"], 16)
        with self.assertRaisesRegex(ValueError, "sharing"):
            lanes_diagram.request(nodes, [parent, {"display": "grid"}, item], 0, True)

    def test_definite_item_alignment_in_both_axes(self):
        parent = lane(direction="rtl", height="200px", **{"align-content": "end", "justify-items": "start"})
        item = child(width="20px", direction="rtl", **{"align-self": "center"})
        c = lanes_diagram.request(tree(), [parent, item], 0, False)
        self.assertIn("direction:rtl", c["declarations"])
        self.assertIn("align-content:end", c["declarations"])
        self.assertIn("align-self:center", c["children"][0]["declarations"])
        del item["width"]
        self.assertTrue(lanes_diagram.request(tree(), [parent, item], 0, False)["context"]["lane_flow"])

    def test_signed_stacking_margins_preserve_specified_content(self):
        for rows, side, axis in [(False, "top", "height"), (True, "right", "width")]:
            parent = lane(**{"grid-lanes-direction": "row" if rows else "column"})
            item = child(width="15px", height="15px", **{"margin-" + side: "-60px"})
            box = lanes_diagram.request(tree(), [parent, item], 0, True)["children"][0]
            self.assertEqual((box["margin_" + side], box[axis]), (-60, 15))
            del item[axis]
            with self.assertRaisesRegex(ValueError, "signed"):
                lanes_diagram.request(tree(), [parent, item], 0, True)

    def test_intrinsic_row_measurement_and_auto_margin(self):
        parent = {"display": "grid-lanes", "grid-template-rows": "auto", "width": "150px"}
        nodes = tree()
        nodes[1]["text"] = "XXX XXX"
        item = {"width": "min-content", "margin-top": "auto", "margin-left": "4px",
                "font-family": "Ahem", "font-size": "10px", "line-height": "10px"}
        check = lanes_diagram.request(nodes, [parent, item], 0, True)
        self.assertTrue(check["context"]["lane_flow"])
        box = check["children"][0]
        self.assertIn("width:min-content", box["declarations"])
        self.assertIn("margin-top:auto", box["declarations"])
        self.assertEqual((box["margin_left"], box["min_content"], box["max_content"]), (4, 30, 70))

    def test_draft_cascade_isolated_and_missing_capability_rejected(self):
        calls = []

        def styles(inputs, browser):
            calls.append([s["lanes"] for s in inputs])
            return [None] * len(inputs)

        with tempfile.TemporaryDirectory() as tmp:
            grid = Path(tmp)
            (grid / "grid-lanes").mkdir()
            paths = ["grid-lanes/test.html", "ordinary.html"]
            for name, ref in zip(paths, ("../ref.html", "ref.html"), strict=True):
                (grid / name).write_text(f'<link rel="match" href="{ref}"><div></div>', "utf-8")
            (grid / "ref.html").write_text("<div></div>", "utf-8")
            files = inventory.inventory(grid, [*paths, "ref.html"])
            with patch.object(cascade, "computed_styles", side_effect=styles):
                checks = reftest.collect(grid, files, paths, "cascade")
        self.assertEqual(calls, [[False, False], [True, True]])
        self.assertEqual(checks[paths[0]][0]["kind"], "unsupported")
        self.assertIn("CSS cascade support", checks[paths[0]][0]["reason"])
        self.assertIn("grid-lanes-direction", cascade.PROPERTIES)
        self.assertIn("grid-lanes-pack", cascade.PROPERTIES)
        self.assertIn("fit-tolerance", cascade.PROPERTIES)
        self.assertIn("key === 'transform'", cascade.SCRIPT)


if __name__ == "__main__":
    unittest.main()
