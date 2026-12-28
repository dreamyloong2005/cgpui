"""The image, its CSS background and layout are distinct observations."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import evaluate, protocol, square_boxes, square_paint


class ImagePaintTests(unittest.TestCase):
    def setUp(self):
        nodes = [dict(tag="div", text="", attrs={}, parent=-1),
                 dict(tag="img", text="", attrs={}, parent=0, image=dict(image_width=4, image_height=3))]
        styles = [{"display": "flex", "width": "40px", "height": "30px"},
                  {"width": "40px", "height": "30px", "background-color": "rgb(255, 0, 0)"}]
        boxes, layers = square_boxes.build(0, {"nodes": nodes}, styles, {1: 32768})
        self.case = dict(kind="square", boxes=boxes, layers=layers, expected=[[0, 0, 40, 30, 32768]])
        square_paint.prepare(self.case)
        self.rects = "0 0 40 30 0 0 40 30"
        self.red = "0 0 40 30 16711680 0"
        self.image = "0 0 40 30 I 1 4 3 0"

    def check(self, *draws):
        answer = f"{self.rects}|40 30 {len(draws)} " + " ".join(draws)
        return evaluate.compare(self.case, [("ok", answer)])

    def test_request_has_only_source_background_not_resource_or_reference(self):
        request, = protocol.requests(self.case)
        self.assertTrue(request.startswith("paint image "))
        self.assertIn("image_background 16711680", request)
        self.assertNotIn("32768", request)
        changed = deepcopy(self.case)
        changed["expected"][0][-1] = 123456
        self.assertEqual(protocol.requests(changed), [request])

    def test_missing_fake_and_wrong_asset(self):
        for draws in [(self.red,), (self.image,), (self.red, "0 0 40 30 32768 0"),
                      (self.red, "0 0 40 30 I 2 4 3 0"), (self.red, "0 0 40 30 I 1 5 3 0"),
                      (self.red, "0 0 40 30 I 1 4 3 1 0 0 40 nan"), ("0 0 40 30 123 0", self.image)]:
            with self.assertRaises(ValueError):
                self.check(*draws)

    def test_clipped_image_paint_and_original_layout_both_must_pass(self):
        self.assertEqual(self.check(self.red, self.image)["status"], "passed")
        self.assertEqual(self.check(self.image, self.red)["status"], "failed")
        clipped = "0 0 40 30 I 1 4 3 1 0 0 39 30"
        result = self.check(self.red, clipped)
        self.assertEqual(result["differing_pixels"], 30)
        self.assertEqual(result["layout_ink"]["status"], "passed")
        self.assertEqual(result["image_draw"]["bounds"], [0, 0, 40, 30])
        self.rects = "0 0 40 30 0 0 39 30"
        result = self.check(self.red, self.image)
        self.assertEqual(result["status"], "failed")
        self.assertEqual(result["layout_ink"]["differing_pixels"], 30)

    def test_relayout_requires_final_native_asset(self):
        self.case["before"] = deepcopy(self.case["boxes"])
        prior = self.case["before"][0]["children"][0]
        prior.pop("image_width")
        prior.pop("image_height")
        prior["pending_image"] = True
        self.assertTrue(protocol.requests(self.case)[0].startswith("paint image relayout 1 "))
        self.assertEqual(self.check(self.red, "0 0 40 30 I 2 4 3 0")["status"], "passed")
        with self.assertRaises(ValueError):
            self.check(self.red, self.image)

    def test_background_alone_is_not_resource_evidence(self):
        nodes = [dict(tag="div", text="", attrs={}, parent=-1),
                 dict(tag="img", text="", attrs={}, parent=0, image=dict(image_width=1, image_height=1))]
        for style, image in [({"background-color": "rgb(0, 128, 0)"}, None), ({"opacity": "0"}, 32768)]:
            styles = [{"display": "flex"}, style]
            boxes, layers = square_boxes.build(0, {"nodes": nodes}, styles, {1: image})
            case = dict(kind="square", boxes=boxes, layers=layers)
            square_paint.prepare(case)
            self.assertTrue(protocol.requests(case)[0].startswith("layout "))

