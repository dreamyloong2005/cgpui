"""Independent native command equivalence, never a substitute color for PNG data."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import external_assets, lanes_bitmap, protocol, reftest

DIGEST, = external_assets.IMAGES.values()


def node():
    return dict(tag="img", parent=-1, text="", line=10, attrs={},
                image=dict(image_width=320, image_height=240, asset_sha256=DIGEST))


class BitmapTest(unittest.TestCase):
    def setUp(self):
        self.style = {"display": "grid-lanes", "contain": "size", "contain-intrinsic-width": "100px",
                      "contain-intrinsic-height": "200px", "overflow-x": "clip", "overflow-y": "clip"}
        self.ref = {"display": "inline", "width": "100px", "height": "200px",
                    "overflow-x": "clip", "overflow-y": "clip"}

    def pair(self, change=None):
        return lanes_bitmap.pair([node()], [self.style], [node()], [self.ref | (change or {})], "ref.html")

    def test_native_input_is_independent(self):
        check = self.pair()
        self.assertEqual(protocol.request(0, check), protocol.request(0, self.pair({"height": "160px"})))
        self.assertNotIn("width", check["context"])
        self.assertNotIn("inner_width", check["reference_case"]["context"])
        self.assertNotEqual(protocol.request(0, check), protocol.request(0, check["reference_case"]))
        self.style["contain-intrinsic-width"] = "120px"
        self.assertNotEqual(protocol.request(0, check), protocol.request(0, self.pair()))

    def test_compare_every_command_and_all_destinations(self):
        check = self.pair()
        value = DIGEST + " 0 0 100 200"
        refs = [("ok", value)]
        self.assertEqual(reftest.compare(check, value, refs)["status"], "passed")
        self.assertEqual(reftest.compare(check, value)["status"], "failed")
        for bad in ("", value+" "+value, DIGEST+" 1 0 100 200", DIGEST+" 0 0 99.999 200",
                    DIGEST+" 0 0 0 0", DIGEST+" nan 0 100 200", "0"*64+" 0 0 100 200"):
            with self.subTest(value=bad):
                self.assertEqual(reftest.compare(check, bad, refs)["status"], "failed")
                self.assertEqual(reftest.compare(check, bad, [("ok", bad)])["status"], "failed")

    def test_reject_changed_sampling_tint_position_or_clip(self):
        for patch in ({"background-color": "rgb(1, 2, 3)"}, {"position": "relative"}, {"opacity": "0.7"},
                      {"overflow-y": "visible"}, {"object-fit": "contain"}, {"object-position": "0px 0px"},
                      {"clip-path": "inset(1px)"}, {"transform": "rotate(1deg)"}, {"::after": {}}):
            with self.subTest(patch=patch):
                with self.assertRaises(ValueError):
                    self.pair(patch)
                with self.assertRaises(ValueError):
                    lanes_bitmap.pair([node()], [self.style | patch], [node()], [self.ref], "ref.html")
        for key, value in (("asset_sha256", "f"*64), ("image_width", 1)):
            other = node()
            other["image"][key] = value
            with self.assertRaises(ValueError):
                lanes_bitmap.pair([node()], [self.style], [other], [self.ref], "ref.html")


if __name__ == "__main__":
    unittest.main()
