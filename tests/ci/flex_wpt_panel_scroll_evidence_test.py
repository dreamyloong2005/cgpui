"""Require source content and scroll state as well as the surface digests."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support.panel_evidence import panel_method


class ScrollEvidence(unittest.TestCase):
    def test_matrix_retains_both_orders_and_the_scrollport(self):
        labels = ["1", "2", "3"]
        source = dict(items=[dict(text=t) for t in labels])
        target = dict(items=list(reversed(source["items"])), delta={"Left": 15})
        rect = [0, 0, 120, 50, 0]
        ink = dict(viewport=rect[:4], clip=[2, 2, 116, 46], rectangles=[rect], control_rectangles=[rect],
                   glyph_runs=labels, control_glyph_runs=labels[::-1], control_offset=[15, 0],
                   actual_sha256="a"*64, control_sha256="a"*64, match=True)
        case = dict(surface=dict(scroll_matrix=[source]), scroll_matrix_controls=[target], scroll_matrix_ink=[ink])
        self.assertEqual(panel_method(case, True), "native-panel")
        for key in ("viewport", "clip", "glyph_runs", "control_glyph_runs", "control_offset", "rectangles"):
            bad = deepcopy(case)
            del bad["scroll_matrix_ink"][0][key]
            self.assertEqual(panel_method(bad, True), "non-pixel", key)
        ink["control_glyph_runs"] = ["2", "2", "3"]
        self.assertEqual(panel_method(case, True), "non-pixel")

    def test_gradient_requires_the_native_crop_and_both_paints(self):
        rect = [0, 0, 20, 5, 0]
        fill = [0x00ff00, 0, 0xffffff]
        ink = dict(viewport=rect[:4], rectangles=[rect], control_rectangles=[rect],
                   glyph_runs=[], control_glyph_runs=[], actual_sha256="a"*64, control_sha256="a"*64,
                   match=True, differing_pixels=0, radial_pixels=100, radial=fill, control_radial=fill,
                   draw=dict(clip=rect[:4], bounds=rect[:4], rgb=0))
        case = dict(surface=dict(overflow=[[{}, dict(radial=fill)]]),
                    overflow_controls=[dict(items=[{}, dict(radial=fill)])], overflow_ink=[ink])
        self.assertEqual(panel_method(case, True), "native-panel")
        for key in ("draw", "radial", "control_radial", "radial_pixels", "control_rectangles"):
            bad = deepcopy(case)
            del bad["overflow_ink"][0][key]
            self.assertEqual(panel_method(bad, True), "non-pixel", key)


if __name__ == "__main__":
    unittest.main()
