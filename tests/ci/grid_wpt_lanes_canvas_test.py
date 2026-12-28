"""The initial offsetTop read and both independent native reflows are required."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import lanes_canvas as canvas, reftest


def page(lanes, rows):
    nodes = [dict(tag="div", line=1, text=""), dict(tag="div", line=2, text=""),
             dict(tag="canvas", image=dict(image_width=42, image_height=21, image_canvas=True))]
    styles = [{"width": "400px", "height": "128px"},
              {"display": "inline-grid-lanes" if lanes else "inline-grid",
               "grid-template-" + ("rows" if rows else "columns"): "auto",
               "width": "min-content", "height": "100%", "background-color": "rgb(12, 14, 16)"},
              {"height": "100%", "overflow-x": "clip", "overflow-y": "clip", "aspect-ratio": "auto 42 / 21"}]
    return nodes, styles


class RetainedCanvasTest(unittest.TestCase):
    def test_only_an_inert_tree_and_one_literal_flush_and_mutation(self):
        source = """<div id="target" style="height:128px;width:400px">
          <div style="display:inline-grid;height:100%">
            <canvas width=42 height=21 style="height:100%"></canvas>
          </div></div>
          <script>document.body.offsetTop;
            document.getElementById('target').style.height='84px';</script>"""
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "test.html"
            path.write_text(source)
            doc = canvas.source(path, path.parent)
            self.assertEqual(doc["canvas_resize"], "84px")
            self.assertEqual(doc["nodes"][-1]["image"]["image_width"], 42)
            for key, value in (("document.body.offsetTop;", ""), ("style.height", "style.width"),
                               ("128px", "128px!important"), ("</script>", "x();</script>"),
                               ('id="target"', 'id="other"'), ("</canvas>", "X</canvas>")):
                with self.subTest(key=key), self.assertRaises(ValueError):
                    path.write_text(source.replace(key, value))
                    canvas.source(path, path.parent)

    def test_independent_grid_and_row_or_column_lanes_keep_canvas_percentages(self):
        for rows in (True, False):
            request = canvas.pair(*page(True, rows), *page(False, True), "ref", "84px", "84px")
            self.assertEqual(request["context"]["lane_rows"], rows)
            self.assertNotIn("grid_profile", request["reference_case"]["context"])
            for c in (request, request["reference_case"]):
                self.assertEqual(c["property"], "lane-canvas")
                self.assertIn("inline-size:min-content", c["declarations"])
                self.assertNotIn("width", c["context"])
                self.assertEqual(c["context"]["final_height"], 84)
                self.assertEqual(c["context"]["initial_height"], 128)
                self.assertIn("height:100%", c["children"][0]["declarations"])
        with self.assertRaises(ValueError):
            canvas.pair(*page(True, True), *page(False, True), "ref", "80px", "81px")
        for i, change in ((1, {"width": "auto"}), (2, {"width": "50px"}),
                          (2, {"height": "90%"}), (2, {"aspect-ratio": "1 / 1"})):
            test = page(True, True)
            test[1][i].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                canvas.pair(*test, *page(False, True), "ref", "84px", "84px")

    def test_requires_both_frames_and_a_real_intrinsic_width_change(self):
        request = canvas.pair(*page(True, True), *page(False, True), "ref", "84px", "84px")
        value = "0 0 256 128 12 14 16 | 0 0 168 84 12 14 16"
        def compare(a, b):
            return reftest.compare(request, a, [("ok", b)])["status"]
        self.assertEqual(compare(value, value), "passed")
        for bad in (value.split("|")[1], value.replace("168", "256"), value.replace("84", "128"),
                    value.replace("168", "nan"), value.replace("14", "15")):
            self.assertEqual(compare(bad, bad), "failed")
        self.assertEqual(compare(value.replace("256", "240"), value), "failed")
        self.assertEqual(compare(value, value.replace("168", "168.01")), "failed")


if __name__ == "__main__":
    unittest.main()
