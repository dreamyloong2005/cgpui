"""Replaced descendants retain percentage dependencies until native layout."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import descendant_image, protocol


class DescendantImageTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [dict(tag=tag, text="", parent=i-1, line=i+1)
                      for i, tag in enumerate(("div", "div", "div", "canvas"))]
        self.nodes[-1]["image"] = dict(image_width=18, image_height=6, image_canvas=True)
        self.styles = [{"width": "250px"},
                       {"display": "grid", "height": "140px", "grid-template-rows": "80px",
                        "background-color": "rgb(2, 17, 36)"},
                       {"height": "75%"},
                       {"display": "inline", "height": "50%", "aspect-ratio": "auto 18 / 6"}]

    def test_only_authored_sizes_and_external_available_space(self):
        for frame in ({"float": "left"}, {"display": "inline-grid"},
                      {"width": "min-content"}, {"width": "fit-content"}, {"width": "max-content"}):
            styles = list(self.styles)
            styles[1] = styles[1] | frame
            self.assertTrue(descendant_image.matches(self.nodes, styles, 0))
            result = descendant_image.request(self.nodes, styles, 0, False)
            self.assertEqual(result["context"]["available_width"], 250)
            self.assertEqual(result["context"]["fill_g"], 17)
            self.assertNotIn("width", result["context"])
            self.assertIn("grid-template-rows:80px", result["declarations"])
            self.assertIn("inline-size:" + frame["width"] if "width" in frame else "display:inline-grid",
                          result["declarations"])
            block, image = protocol.flatten(result["children"])
            self.assertEqual((block["child_count"], block["height_percent"]), (1, 75))
            self.assertEqual((image["image_width"], image["image_height"]), (18, 6))
            self.assertEqual(image["height_percent"], 50)
            self.assertIn("image_canvas 1", protocol.request(0, result))
            for box in (block, image):
                self.assertFalse(box.keys() & {"width", "height", "max_content"})

    def test_reject_unmodeled_flow_paint_or_geometry(self):
        for i, mutation in ((0, {"width": "auto"}), (1, {"float": "right"}),
                            (1, {"grid-template-rows": "auto"}), (2, {"position": "absolute"}),
                            (3, {"height": "40px"}), (3, {"background-color": "rgb(2, 3, 4)"})):
            styles = list(self.styles)
            styles[i] = styles[i] | mutation
            with self.subTest(mutation=mutation), self.assertRaises(ValueError):
                descendant_image.request(self.nodes, styles, 0, False)
        for change in ({"parent": 1}, {"text": "fallback"}, {"image": {}}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                descendant_image.request([*self.nodes[:-1], self.nodes[-1] | change], self.styles, 0, False)

    def test_structure(self):
        self.assertLessEqual(len(Path(descendant_image.__file__).read_text().splitlines()), 75)


if __name__ == "__main__":
    unittest.main()
