"""Overflow reftests must retain independent scroll and paint observables."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import lanes_scrollport, protocol, reftest


def node(parent):
    return dict(tag="div", text="", parent=parent, line=1, attrs={})


def pair():
    viewport = {"overflow-x": "auto", "overflow-y": "auto", "width": "100px", "height": "100px",
                "background-color": "rgb(128, 128, 128)"}
    test = dict(viewport, display="grid-lanes",
                **{"grid-template-rows": "100px", "box-sizing": "border-box", "padding-bottom": "50px"})
    spacer = {"width": "50px", "height": "150px"}
    return [node(-1)], [test], [node(-1), node(0)], [viewport, spacer], "ref.html", reftest.caption


class ScrollportTest(unittest.TestCase):
    def test_padding_and_independent_spacer(self):
        request = lanes_scrollport.request(*pair())
        context = request["context"]
        self.assertEqual((context["height"], context["padding_bottom"]), (50, 50))
        self.assertEqual(request["children"], [])
        target = request["reference_case"]
        self.assertTrue(target["context"]["block_spacer"])
        self.assertNotIn("grid_profile", target["context"])
        self.assertEqual(target["children"][0]["height"], 150)
        before = protocol.request(0, request)
        target["children"][0]["height"] = 1
        self.assertEqual(before, protocol.request(0, request))

    def test_nonopaque_item_keeps_alpha_and_requires_fixed_dimensions(self):
        nodes, styles, *rest = pair()
        nodes.append(node(0))
        styles.append({"width": "40px", "height": "50px", "background-color": "rgba(14, 20, 40, 0.6)"})
        child, = lanes_scrollport.request(nodes, styles, *rest)["children"]
        self.assertEqual((child["fill_r"], child["fill_alpha"]), (14, 0.6))
        for key, value in (("width", "50%"), ("margin-top", "-20px"), ("position", "absolute")):
            with self.subTest(key=key), self.assertRaises(ValueError):
                lanes_scrollport.request(nodes, [styles[0], styles[1] | {key: value}], *rest)

    def test_different_thumb_range_gutter_or_color_cannot_pass(self):
        request = lanes_scrollport.request(*pair())
        stream = "100 100 83 100 83 150 17 13: 0 0 100 100 0.5 0.5 0.5 1"
        compare = lambda data: reftest.compare(request, data, [("ok", stream)])["status"]
        self.assertEqual(compare(stream), "passed")
        for data in ("", stream.replace("150", "160"), stream.replace("17", "16"),
                     stream.replace("0.5", "0.6"), stream.replace("100 83", "100 82"),
                     stream.replace("150", "nan"), stream.split(":")[0] + ":"):
            self.assertEqual(compare(data), "failed")
