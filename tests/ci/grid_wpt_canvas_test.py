"""Only an inert, unpainted canvas is a transparent replaced bitmap."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import diagram, images, reftest, reference_blocks
from grid_wpt_support.measurements import Layout


def fixture(markup):
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "test.html"
        path.write_text("<div>" + markup + "</div>")
        return reftest.source(path, path.parent)["nodes"]


class CanvasTest(unittest.TestCase):
    def setUp(self):
        self.styles = [{"display": "grid", "width": "50px"},
                       {"aspect-ratio": "auto 25 / 10", "height": "50%",
                        "background-color": "rgb(1, 2, 3)", "overflow-x": "clip",
                        "overflow-y": "clip"}]

    def test_natural_size_is_not_a_css_width_or_height(self):
        nodes = fixture("<canvas width=25 height=10></canvas>")
        self.assertEqual(nodes[1]["attrs"], {"width": "25", "height": "10"})
        geometry = Layout(nodes, self.styles).item(1, [])
        paint, = diagram.request(nodes, self.styles, 0)["children"]
        for b in (geometry, paint):
            self.assertNotIn("width", b)
            self.assertNotIn("height", b)
            self.assertEqual((b["image_width"], b["image_height"]), (25, 10))
            self.assertEqual(b["height_percent"], 50)
        self.assertTrue(paint["image_canvas"])
        self.assertNotIn("image_canvas", geometry)
        self.assertNotIn("image_r", paint)
        self.assertEqual(paint["fill_r"], 1)
        self.assertEqual(fixture("<canvas></canvas>")[1]["image"],
                         dict(image_width=300, image_height=150, image_canvas=True))

    def test_image_attribute_hints_not_natural_size(self):
        asset = dict(image_width=7, image_height=5, image_r=3, image_g=4, image_b=5)
        with patch.object(images, "load", return_value=asset):
            node = fixture("<img src='p.png' width=99 height=77>")[1]
        self.assertEqual(node["attrs"], dict(width="99", height="77"))
        self.assertEqual(node["image"], asset)
        self.assertNotIn("src", node["attrs"])

    def test_unmodeled_canvas_content_or_sources_fail_closed(self):
        for bad in ("<canvas width=0></canvas>", "<canvas width='10%'></canvas>",
                    "<canvas height=5000></canvas>", "<canvas src='pic.png'></canvas>",
                    "<canvas></canvas><script>draw();</script>", "<canvas onload='draw()'></canvas>"):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                fixture(bad)
        for content in ("fallback", "<span></span>"):
            nodes = fixture("<canvas>" + content + "</canvas>")
            with self.assertRaises(ValueError):
                diagram.request(nodes, self.styles + [{}]*(len(nodes)-2), 0)
        nodes = fixture("<canvas></canvas>")
        nodes[1]["image"]["image_g"] = 255
        with self.assertRaisesRegex(ValueError, "ambiguous"):
            diagram.request(nodes, self.styles, 0)

    def test_auto_margin_moves_the_box(self):
        nodes = fixture("<canvas width=25 height=10></canvas>")
        self.styles[1]["margin-right"] = "auto"
        item, = diagram.request(nodes, self.styles, 0)["children"]
        self.assertIn("margin-right:auto", item["declarations"])
        self.styles[1]["margin-right"] = "2px"
        with self.assertRaisesRegex(ValueError, "margin"):
            diagram.request(nodes, self.styles, 0)

    def test_only_transparent_intrinsic_inline_canvas_can_reduce_to_metrics(self):
        nodes = fixture("<div><canvas width=40 height=30></canvas></div>")
        styles = [self.styles[0], {"line-height": "0px"},
                  {"line-height": "0px", "aspect-ratio": "auto 40 / 30", "display": "inline"}]
        item, = diagram.request(nodes, styles, 0)["children"]
        self.assertEqual((item["min_content"], item["line_height"], item["baseline_y"]), (40, 30, 30))
        for mutation in ({"background-color": "rgb(5, 6, 7)"}, {"height": "50%"},
                         {"display": "block"}, {"line-height": "20px"}, {"aspect-ratio": "2 / 1"}):
            with self.subTest(mutation=mutation), self.assertRaises(ValueError):
                diagram.request(nodes, [*styles[:2], styles[-1] | mutation], 0)

    def test_ownership(self):
        self.assertLessEqual(len(Path(images.__file__).read_text().splitlines()), 130)
        self.assertLessEqual(len(Path(reference_blocks.__file__).read_text().splitlines()), 100)


if __name__ == "__main__":
    unittest.main()
