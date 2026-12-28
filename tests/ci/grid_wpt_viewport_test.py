"""Explicit body margins alter the containing block and expose negative overflow."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import viewport


def margins(*values):
    wrapper = {"margin-" + k: str(v) + "px" for k, v in zip(("top", "right", "bottom", "left"), values)}
    return viewport.origin([{"wrapper": ({}, wrapper)}], diagram=True)


class InsetGridTest(unittest.TestCase):
    def test_body_reduces_available_width_and_offsets_native_paint(self):
        nodes = [{"parent": -1, "line": 1, "tag": "div", "text": ""}]
        test = [{"display": "grid-lanes", "grid-template-columns": "40px"}]
        ref = [{"display": "grid", "width": "50%"}]
        check = viewport.inset_pair(nodes, test, nodes, ref, "ref.html", margins(12, 80, 5, 20), True)
        actual, expected = check["context"], check["reference_case"]["context"]
        self.assertEqual((actual["width"], expected["width"]), (700, 350))
        for box in actual, expected:
            self.assertEqual((box["shift_x"], box["shift_y"]), (20, 12))
        with self.assertRaisesRegex(ValueError, "inset document"):
            viewport.inset_pair(nodes, test, nodes, [dict(ref[0], position="absolute")],
                                "ref.html", margins(12, 80, 5, 20), True)

    def test_unrepresentable_margins_and_partial_resets_are_rejected(self):
        for sizes in ((1.5, 0, 0, 0), (-1, 0, 0, 0), (2, 5)):
            with self.assertRaises(ValueError):
                margins(*sizes)
        self.assertNotEqual(margins(1, 2, 3, 4), margins(4, 3, 2, 1))
