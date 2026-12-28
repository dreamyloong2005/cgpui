"""Gap paint must use the live tree and retain the independent margin oracle."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import evaluate, gap_ink_control, protocol, row_ink_atlas


class GapInk(unittest.TestCase):
    def setUp(self):
        control = dict(style={"display": "flex", "background-color": "green", "block-size": "4px"},
                       children=[dict(style={"inline-size": "4px", "background-color": "red"}),
                                 dict(style={"inline-size": "3px", "background-color": "blue",
                                             "margin-inline-start": "1px"})])
        self.case = dict(kind="gap", comparison="margin-control-border-boxes", surface={"gap": True},
                         boxes=[dict(width=8, height=4, style="display:flex;gap:1px",
                                     children=[dict(width=4), dict(width=3)])],
                         identities=[None, None, None, "flex", 32768, [[None, 0, 0xff0000], [None, 0, 255]]],
                         expected=dict(control=control, em=None, body=8))
        self.layout = "0 0 8 4 0 0 4 4 5 0 3 4"
        self.stream = "3 R 0 0 8 4 0 128 0 R 0 0 4 4 255 0 0 R 5 0 3 4 0 0 255"

    def compare(self, layout=None, paint=None):
        return evaluate.compare(self.case, [("ok", (layout or self.layout) + "|" + (paint or self.stream))])

    def test_reference_colors_are_never_sent_to_layout(self):
        changed = deepcopy(self.case)
        changed["expected"] = None
        self.assertEqual(protocol.requests(changed), protocol.requests(self.case))
        self.assertTrue(protocol.requests(changed)[0].startswith("panel gap "))
        self.assertTrue(self.compare()["gap_ink"]["match"])
        self.case["expected"]["control"]["style"]["background-color"] = "red"
        self.assertEqual(self.compare()["status"], "failed")

    def test_independent_pixel_and_box_failures(self):
        self.assertEqual(self.compare()["status"], "passed")
        bad = self.compare(paint=self.stream.replace("128", "127"))
        self.assertEqual((bad["max_error"], bad["status"]), (0, "failed"))
        wrong = self.compare(layout=self.layout.replace("5 0", "5.2 0"))
        self.assertTrue(wrong["gap_ink"]["match"])
        self.assertEqual(wrong["status"], "failed")

    def test_vertical_mask_rotates_after_phase_selection(self):
        probe = "atlas 1 0 0" + "".join(f" G 58 1 0 0 2 3 0 0 0 a{i}1122334455" for i in range(4))
        rotated = row_ink_atlas.word(probe, "X", 10.25, -12, 0xffffff, sideways=True)
        self.assertEqual(rotated.split(), "G 58 1 9 10 3 2 255 255 255 4422a1553311".split())

    def test_rtl_line_keeps_latin_order_and_uses_its_own_space(self):
        def atlas(char):
            mask = f" G {ord(char):x} 1 0 0 1 1 0 0 0 ff"
            return "2 5 10 atlas 1 0 0" + mask*4
        host = dict(style={"background-color": "green", "direction": "rtl", "line-height": "14px"},
                    children=[dict(style={"background-color": "red"}, text="X Y Z")])
        pane = [0, 0, 14, 30]
        commands = gap_ink_control.stream(host, [pane, pane], map(atlas, "XYZ"))
        self.assertIn("G 58 1 2 2 ", commands)
        self.assertIn("G 59 1 9 2 ", commands)
        self.assertIn("G 5a 1 9 16 ", commands)
        with self.assertRaises(ValueError):
            gap_ink_control.stream(host, [pane, pane], map(atlas, "XY"))


if __name__ == "__main__":
    unittest.main()
