"""checkLayout expectations are kept out of the native lanes wire request."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
import grid_wpt
from grid_wpt_support import cascade, geometry, inventory, lanes_baselines, lanes_geometry, protocol

NAME = "grid-lanes/track-sizing/auto-repeat/case.html"
SOURCE = """<!doctype html>
<script src="/resources/check-layout-th.js"></script>
<body onload="checkLayout('.lanes');">
<div><div class="lanes" data-expected-width="320" data-expected-height="200">
  <div data-offset-x="200" data-expected-width="100"></div>
</div></div>
</body>"""


def styles():
    return [{"width": "600px", "height": "250px", "wrapper": [{}, {}]},
            {"display": "grid-lanes", "selected": True, "position": "relative",
             "min-width": "50%", "min-height": "80%", "float": "left",
             "border-left-style": "solid", "border-right-style": "solid",
             "border-left-width": "10px", "border-right-width": "10px",
             "grid-template-columns": "repeat(auto-fill, 100px)"},
            {"width": "100%", "height": "200px", "grid-column-start": "-2"}]


class LaneGeometryTest(unittest.TestCase):
    def run_fixture(self, source=SOURCE, computed=styles, name=NAME):
        with tempfile.TemporaryDirectory() as tmp:
            grid = Path(tmp)
            (grid / name).parent.mkdir(parents=True)
            (grid / name).write_text(source, encoding="utf-8")
            files = inventory.inventory(grid, [name])

            def cascade_only(batch, browser):
                self.assertTrue(batch[0]["lanes"])
                self.assertTrue(batch[0]["check_wrapper"])
                return [computed()]

            with patch.object(cascade, "computed_styles", side_effect=cascade_only):
                result, = grid_wpt.collect(grid, files, "geometry", "*", "cascade")
            return result

    def test_percentage_limits_offsets_and_expected_isolation(self):
        case = self.run_fixture()
        self.assertEqual(case["kind"], "geometry")
        self.assertEqual(case["context"]["grid_profile"], 1)
        self.assertEqual(case["context"]["min_width"], 320)
        self.assertEqual(case["context"]["min_height"], 200)
        self.assertTrue(case["context"]["lane_intrinsic"])
        self.assertNotIn("width", case["context"])
        self.assertEqual(case["children"][0]["declarations"], "grid-column-start:-2")
        bounds = "0 0 320 200 210 0 100 200 :" + " 0" * 16
        self.assertEqual(geometry.compare_bounds(case, bounds)["status"], "passed")
        changed = self.run_fixture(SOURCE.replace('data-offset-x="200"', 'data-offset-x="205"'))
        self.assertEqual(protocol.request(0, case), protocol.request(0, changed))
        mismatch, = geometry.compare_bounds(changed, bounds)["differences"]
        self.assertEqual((mismatch["attribute"], mismatch["actual"]), ("data-offset-x", 200))

    def test_unsupported_snapshots_are_not_dropped(self):
        for i, prop, value in ((0, "transform", "scale(2)"), (1, "display", "grid"),
                               (1, "grid-template-columns", "none"), (1, "grid-template-rows", "auto"),
                               (1, "direction", "rtl"), (2, "position", "absolute")):
            def modified():
                current = styles()
                current[i][prop] = value
                return current
            with self.subTest(prop=prop):
                self.assertEqual(self.run_fixture(computed=modified)["kind"], "unsupported")
        self.assertEqual(self.run_fixture(computed=lambda: None)["kind"], "unsupported")
        for source in (SOURCE.replace("data-offset-x", "data-expected-scroll-width"),
                       SOURCE.replace('data-offset-x="200"', 'data-offset-x="nan"'),
                       SOURCE + "<script>doSomethingElse();</script>"):
            self.assertEqual(self.run_fixture(source)["kind"], "unsupported")
        self.assertEqual(self.run_fixture(name="grid-lanes/invalidation/change.html")["kind"], "unsupported")

    def test_label_characters_not_browser_advances(self):
        def percentage():
            current = styles()
            current[1].update({"grid-template-columns": "repeat(auto-fill, 25%)", "height": "200px"})
            return current
        case = self.run_fixture(SOURCE.replace('100"></div>', '100">Cell 1</div>'), percentage)
        leaf, = case["children"]
        self.assertEqual("".join(chr(leaf[f"label_{i}"]) for i in range(6)), "Cell 1")
        self.assertFalse(leaf.keys() & {"min_content", "max_content", "space_width"})

    def test_distinct_grid_axes(self):
        def rows():
            parent, style, leaf = styles()
            del style["grid-template-columns"]
            style["grid-template-rows"] = "repeat(auto-fill, auto)"
            return [parent, style, {"width": "300px", "height": "50px", "grid-row-start": "-2"}]
        case = self.run_fixture(computed=rows)
        self.assertTrue(case["context"]["lane_rows"])
        self.assertIn("grid-template-rows:repeat(auto-fill, auto)", case["declarations"])
        self.assertIn("grid-row-start:-2", case["children"][0]["declarations"])

    def test_vertical_minimum_probes_preserve_logical_tracks_and_outer_decorations(self):
        nodes = [dict(tag="div", text="", parent=i, line=1, attrs={}) for i in (-1, 0, 0)]
        for n in nodes[1:]:
            n["attrs"]["data-expected-height"] = "25"
        nodes[1]["text"] = "XX"
        root = {"display": "grid-lanes", "selected": True, "width": "50px", "height": "50px",
                "grid-template-columns": "minmax(auto, 25px)", "writing-mode": "vertical-rl"}
        word = {"font-family": "Ahem", "font-size": "10px", "line-height": "10px",
                "writing-mode": "vertical-rl"}
        empty = {"margin-top": "5px", "padding-bottom": "2px", "border-top-width": "1px"}
        case, = lanes_geometry.snapshots(nodes, [root, word, empty], True)
        self.assertFalse(case["context"]["lane_rows"])
        self.assertIn("writing-mode:vertical-rl", case["declarations"])
        text, frame = case["children"]
        self.assertTrue(text["vertical"])
        self.assertEqual(text["min_content"], 20)
        self.assertEqual((frame["margin_top"], frame["padding_top"], frame["padding_bottom"]), (5, 1, 2))
        nodes[1]["text"] = "X X"
        with self.assertRaisesRegex(ValueError, "unbreakable"):
            lanes_geometry.snapshots(nodes, [root, word, empty], True)

    def test_orthogonal_unbreakable_run(self):
        nodes = [dict(tag="div", text="", parent=i, line=1, attrs={}) for i in (-1, 0, 0)]
        for n in nodes[1:]:
            n["attrs"]["data-expected-width"] = "60"
        nodes[1]["text"] = "XXXXXX"
        root = {"display": "grid-lanes", "selected": True, "width": "50px", "height": "50px",
                "grid-template-rows": "auto auto", "writing-mode": "vertical-lr"}
        word = {"font-family": "Ahem", "font-size": "10px", "line-height": "10px",
                "grid-row-start": "span 2"}
        case, = lanes_geometry.snapshots(nodes, [root, word, {"grid-row-start": "span 2"}], True)
        self.assertTrue(case["context"]["lane_rows"])
        self.assertIn("writing-mode:horizontal-tb", case["children"][0]["declarations"])
        self.assertIn("grid-row-start:span 2", case["children"][0]["declarations"])
        self.assertEqual(case["children"][0]["min_content"], 60)

    def test_lane_percentages_input_is_fixed_content_not_expected_geometry(self):
        nodes = [dict(tag="div", text="", parent=i-1, line=1, attrs={}) for i in range(4)]
        nodes[2]["attrs"] = {"data-expected-width": "5", "data-expected-height": "12"}
        root = {"display": "inline-grid-lanes", "width": "10px", "height": "10px",
                "grid-template-columns": "3px auto 4px", "selected": True,
                "justify-items": "start", "align-items": "start"}
        item = {"grid-column-start": "2", "min-width": "100%", "writing-mode": "sideways-lr",
                "width": "calc(100% + 2px)", "height": "calc(100% + 2px)"}
        content = {"width": "30px", "height": "30px", "writing-mode": "sideways-lr"}
        def collect():
            case, = lanes_geometry.snapshots(nodes, [{}, root, item, content], percentages=True)
            return case
        probe = collect()
        leaf, = probe["children"]
        self.assertEqual((leaf["block_width"], leaf["block_height"]), (30, 30))
        self.assertIn("width:calc(100% + 2px)", leaf["declarations"])
        self.assertIn("min-width:100%", leaf["declarations"])
        self.assertIn("direction:rtl", leaf["declarations"])
        nodes[2]["attrs"]["data-expected-width"] = "3"
        self.assertEqual(protocol.request(0, probe), protocol.request(0, collect()))
        content["width"] = "100%"
        with self.assertRaisesRegex(ValueError, "length"):
            collect()
        content["width"] = "30px"
        nodes[3]["text"] = "x"
        with self.assertRaisesRegex(ValueError, "fixed-size"):
            collect()

    def test_virtual_baseline_probes_send_text_and_placement_not_shims(self):
        nodes = [dict(tag="div", text="", parent=i, line=1, attrs={}) for i in (-1, 0, 0)]
        nodes[0]["attrs"]["data-expected-height"] = "95"
        nodes[1]["text"] = "É"
        nodes[2]["attrs"]["data-expected-height"] = "25"
        root = {"display": "grid-lanes", "selected": True, "width": "300px",
                "grid-template-rows": "minmax(0px, auto) auto", "align-items": "baseline"}
        glyph = {"font-family": "Ahem", "font-size": "20px", "line-height": "20px",
                 "width": "45px", "grid-row-start": "span 2", "padding-top": "13px"}
        probe = {**glyph, "grid-row-start": "2", "height": "100%", "align-self": "normal"}
        del probe["padding-top"]

        def collect():
            return lanes_baselines.snapshot(nodes, [root, glyph, probe], lanes_geometry.checks)
        check = collect()
        self.assertTrue(check["context"]["lane_baselines"])
        self.assertIn("align-items:baseline", check["declarations"])
        self.assertIn("display:grid-lanes", check["declarations"])
        item, measure = check["children"]
        self.assertEqual((item["word_0"], item["padding_top"], measure["height_percent"]), (20, 13, 100))
        self.assertIn("grid-row-start:span 2", item["declarations"])
        self.assertNotIn("baseline_y", item)
        self.assertNotIn("height", measure)
        nodes[2]["attrs"]["data-expected-height"] = "300"
        self.assertEqual(protocol.request(0, collect()), protocol.request(0, check))
        glyph["font-family"] = "serif"
        with self.assertRaisesRegex(ValueError, "baseline"):
            collect()
        self.assertFalse(lanes_baselines.matches(lanes_baselines.PREFIX + "007.html"))

    def test_absolute_shim_probe_is_not_an_in_flow_measurement(self):
        nodes = [dict(tag="div", text="", parent=i, line=1, attrs={}) for i in (-1, 0, 0, 0)]
        nodes[3]["attrs"]["data-expected-width"] = "99"
        root = {"display": "grid-lanes", "selected": True, "width": "0px", "height": "0px",
                "grid-template-columns": "minmax(auto, 0px)", "justify-items": "baseline",
                "position": "relative", "font-size": "0px"}
        strut = {"font-size": "0px", "writing-mode": "vertical-rl", "padding-left": "15px",
                 "::before": dict(content='""', display="inline-block", width="20px", height="30px", align="top")}
        area = dict(position="absolute", top="0px", right="0px", bottom="0px", left="0px")
        styles = [root, strut, strut, area]
        check, = lanes_baselines.shims(nodes, styles, lanes_geometry.checks)
        self.assertEqual(check["children"][0]["baseline_x"], 20)
        self.assertTrue(check["children"][2]["absolute"])
        self.assertNotIn("width", check["children"][2])
        area["top"] = "2px"
        with self.assertRaisesRegex(ValueError, "absolute"):
            list(lanes_baselines.shims(nodes, styles, lanes_geometry.checks))


if __name__ == "__main__":
    unittest.main()
