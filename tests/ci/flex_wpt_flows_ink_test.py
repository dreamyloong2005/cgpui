"""Paint and layout are separate gates, including nested and replaced flows."""
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import evaluate, flows_rgb, protocol


def scene(leaf, nested=False):
    parent = dict(tag="div", style=dict(display="flex", width="20px"), children=[leaf])
    data = flows_rgb.build(SimpleNamespace(roots=[parent], available=200))
    if nested:
        data["comparison"] = "nested-solid-rgb"
    return dict(kind="reftest" if nested else "flows", expected=[[0, 0, 20, 20, 32768]], **data)


class FlowsInk(unittest.TestCase):
    def setUp(self):
        img = dict(tag="img", image=dict(image_width=1, image_height=1), fill=32768, style={}, children=[])
        self.case = scene(img)
        self.bounds = "0 0 0 20 20 0 0 20 20|20 20 1 "
        self.image = "0 0 20 20 I 1 1 1 0"

    def check(self, draw):
        return evaluate.compare(self.case, [("ok", self.bounds + draw)])

    def test_input_only_and_verified_texture(self):
        line, = protocol.requests(self.case)
        self.assertTrue(line.startswith("paint observed "))
        self.assertNotIn("32768", line)  # Texture, not a substitute green fill.
        self.assertEqual([line], protocol.requests(dict(self.case, expected=None)))
        self.assertEqual(self.check(self.image)["flows_ink"]["images"][0]["size"], [1, 1])
        for bad in ("", "0 0 20 20 32768 0", "0 0 20 20 I 2 1 1 0", "0 0 20 20 I 1 20 20 0"):
            with self.assertRaises(ValueError):
                self.check(bad)

    def test_cropped_image_and_box_size_are_independent(self):
        bad = self.check("0 0 20 20 I 1 1 1 1 0 0 20 19")
        self.assertEqual((bad["status"], bad["differing_pixels"]), ("failed", 0))
        self.assertEqual(bad["flows_ink"]["differing_pixels"], 20)
        self.bounds = self.bounds.replace("20 20|", "19 20|")
        bad = self.check(self.image)
        self.assertEqual((bad["status"], bad["differing_pixels"]), ("failed", 20))
        self.assertEqual(bad["flows_ink"]["status"], "passed")

    def test_zero_alpha_svg_must_still_draw_in_the_right_place(self):
        self.case = scene(dict(tag="img", image=dict(svg_no_ratio=True, image_width=300, image_height=150),
                               fill=None, style=dict(background="green"), children=[]))
        self.assertIn("image_background 32768", protocol.requests(self.case)[0])
        self.bounds = self.bounds[:-2] + "2 0 0 20 20 32768 0 "
        self.assertEqual(self.check("0 0 20 20 I 1 300 150 0")["status"], "passed")
        with self.assertRaises(ValueError):
            self.check("1 0 20 20 I 1 300 150 0")

    def test_nested_stroke_comes_from_subject(self):
        self.case = scene(dict(tag="div", style=dict(border="1px solid green", background="green"),
                               children=[]), nested=True)
        self.assertIn("border_ink 32768", protocol.requests(self.case)[0])
        self.assertEqual(self.check("0 0 20 20 B 1 32768 32768 0")["status"], "passed")
        with self.assertRaises(ValueError):
            self.check("0 0 20 20 B 1 255 32768 0")

    def test_auto_height_host_and_backdrop_are_native(self):
        flex = dict(tag="div", style={"display": "flex", "aspect-ratio": "4"}, children=[])
        parent = dict(tag="div", style=dict(width="200px", background="green"), children=[flex])
        behind = dict(tag="div", style=dict(position="absolute", width="200px", height="50px", background="red"),
                      children=[])
        data = flows_rgb.build(SimpleNamespace(roots=[behind, parent], available=784))
        case = dict(kind="flows", expected=[[0, 0, 200, 50, 32768]], **data)
        backdrop, host = protocol.requests(case)
        self.assertIn("16711680", backdrop)
        self.assertTrue(host.startswith("paint observed 200 -1 "))
        self.assertNotIn("height", host)
        bounds = "0 0 0 200 50 "
        red = ("ok", bounds + "|200 50 1 0 0 200 50 16711680 0")
        green = ("ok", bounds + "0 0 200 50 |200 50 1 0 0 200 50 32768 0")
        self.assertEqual(evaluate.compare(case, [red, green])["status"], "passed")
        with self.assertRaises(ValueError):
            evaluate.compare(case, [green])

    def test_word_ink_and_relayout_are_required(self):
        self.case = scene(dict(tag="div", style=dict(font="20px/1 Ahem", background="green", color="green"),
                               children=[], text="X"))
        self.case.update(before=[dict(self.case["boxes"][0], width=100)])
        line, = protocol.requests(self.case)
        self.assertTrue(line.startswith("paint observed relayout 1 "))
        self.assertIn("glyph_g 128", line)
        green = "0 0 20 20 32768 0 "
        self.bounds = self.bounds[:-2] + "2 "
        with self.assertRaises(ValueError):
            self.check(green * 2)
        self.bounds = "1" + self.bounds[1:]
        self.assertEqual(self.check(green * 2)["flows_ink"]["relayout_steps"], 1)
        with self.assertRaises(ValueError):
            self.check(green)


if __name__ == "__main__":
    unittest.main()
