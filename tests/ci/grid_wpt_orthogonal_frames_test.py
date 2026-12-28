"""The vertical wrapper supplies available width, not a used Grid template."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import orthogonal_frames, protocol


class OrthogonalTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [dict(tag="div", parent=i-1, text="", line=i+1) for i in range(3)]
        self.parent = {"width": "240px", "writing-mode": "vertical-rl"}
        self.grid = {"display": "grid", "grid-template-columns": "repeat(auto-fill, 30px)",
                     "max-width": "stretch"}
        self.item = {"background-color": "rgb(1, 2, 3)", "grid-column-start": "-2"}
        self.actual = [self.parent, self.grid, self.item]
        self.fixed = [self.parent, {"display": "grid", "grid-template-columns": "repeat(8, 30px)"},
                      self.item]

    def translate(self):
        return orthogonal_frames.pair(self.nodes, self.actual, 0, self.nodes, self.fixed, 0, "ref")

    def test_preserves_auto_repeat_and_logical_constraint(self):
        row = self.translate()
        self.assertEqual(row["context"]["available_width"], 240)
        self.assertEqual(row["context"]["vertical_parent_width"], 240)
        self.assertIn("repeat(auto-fill, 30px)", row["declarations"])
        self.assertIn("max-inline-size:stretch", row["declarations"])
        self.assertNotIn("max_width", row["context"])
        self.fixed[1]["grid-template-columns"] = "30px"
        changed = self.translate()
        self.assertEqual(protocol.request(0, row), protocol.request(0, changed))
        self.assertNotEqual(protocol.request(0, row["reference_case"]),
                            protocol.request(0, changed["reference_case"]))

    def test_percent_against_physical_width_not_automatic_height(self):
        self.parent["writing-mode"] = "vertical-lr"
        self.grid["max-width"] = "50%"
        row = self.translate()
        self.assertEqual(row["context"]["max_width"], 120)
        self.assertNotIn("vertical_parent_width", row["context"])

    def test_rejects_painted_or_indefinite_parent_and_equal_queries(self):
        self.fixed = self.actual
        with self.assertRaises(ValueError):
            self.translate()
        for extra in ({"background-color": "rgb(0, 0, 0)"}, {"width": "auto"}, {"padding-left": "1px"}):
            with self.assertRaises(ValueError):
                orthogonal_frames.request(self.nodes, [self.parent | extra, *self.actual[1:]], 0)


if __name__ == "__main__":
    unittest.main()
