"""Solid diagram geometry and paint must both agree with the reference."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import evaluate, protocol


class DiagramInk(unittest.TestCase):
    def setUp(self):
        box = dict(width=10, height=10, children=[dict(width=10)])
        self.case = dict(kind="reftest", comparison="caption-relative-solid-rgb", diagram=True,
                         boxes=[box], layers=[dict(index=0, colors=[0xff0000, 0x008000])],
                         expected=[[0, 0, 10, 10, 0x008000]])
        self.bounds = "0 0 0 10 10 0 0 10 10|10 10 2 "
        self.red = "0 0 10 10 16711680 0 "
        self.green = "0 0 10 10 32768 0 "

    def compare(self, *pieces):
        return evaluate.compare(self.case, [("ok", self.bounds + "".join(pieces))])

    def test_paint_not_inferred_from_boxes(self):
        expected = self.compare(self.red, self.green)
        self.assertEqual(expected["status"], "passed")
        self.assertEqual(expected["diagram_ink"]["differing_pixels"], 0)
        bad = self.compare(self.green, self.red)
        self.assertEqual((bad["status"], bad["differing_pixels"]), ("failed", 0))
        self.assertEqual(bad["diagram_ink"]["differing_pixels"], 100)

    def test_native_ink_does_not_mask_layout_error(self):
        self.bounds = self.bounds.replace("10 10|", "9 10|")
        bad = self.compare(self.red, self.green)
        self.assertEqual((bad["status"], bad["differing_pixels"]), ("failed", 10))
        self.assertEqual(bad["diagram_ink"]["differing_pixels"], 0)

    def test_no_control_fields_and_no_lost_commands(self):
        lines = protocol.requests(self.case)
        self.assertTrue(lines[0].startswith("paint observed "))
        self.assertEqual(lines, protocol.requests(dict(self.case, expected=[])))
        with self.assertRaises(ValueError):
            self.compare(self.red)
        with self.assertRaises(ValueError):
            self.compare(self.red, self.red)

    def test_dynamic_steps_are_observed_not_assumed(self):
        self.case.update(before=[dict(width=20, children=[{}])])
        self.assertTrue(protocol.requests(self.case)[0].startswith("paint observed relayout 1 "))
        with self.assertRaises(ValueError):
            self.compare(self.red, self.green)
        self.bounds = "1" + self.bounds[1:]
        self.assertEqual(self.compare(self.red, self.green)["diagram_ink"]["relayout_steps"], 1)

    def test_outside_outline_is_not_clipped(self):
        outline = [[-1, -1, 12, 1, 0], [-1, 10, 12, 1, 0], [-1, 0, 1, 10, 0], [10, 0, 1, 10, 0]]
        self.case.update(kind="gap", backdrop=[], layers=[dict(nodes=[0xff0000, 0x008000], outline=[1, 0])])
        self.case["expected"].extend(outline)
        self.assertEqual(self.compare(self.red, self.green)["status"], "passed")
        outline[0][-1] = 0xff0000
        self.assertEqual(self.compare(self.red, self.green)["diagram_ink"]["differing_pixels"], 12)


if __name__ == "__main__":
    unittest.main()
