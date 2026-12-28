"""Keep the numbered tiles and solid writing-mode controls independent."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference, reference_labels, reference_tiles


class DigitTests(unittest.TestCase):
    def test_positioned_white_digit_uses_own_atlas_and_reference_line_box(self):
        rect = [0, 0, 40, 40]
        key = ["7", 32768, "1px solid limegreen", [["line-height", "40px"],
               ["color", "white"], ["text-align", "center"]]]
        goal = dict(host=[None, None], outer=rect, items=[[key, rect]])
        case = dict(kind="reftest", comparison="fixed-control-border-boxes", boxes=[dict(children=[{}])],
                    surface=dict(tiles=[[None, None]]), identities=[[key]], expected=[[rect, rect]],
                    tile_controls=[goal])
        ink = ("0 0 40 40 0 0 40 40| 3 R 0 0 40 40 0 128 0 B 1 0 0 40 40 50 205 50 "
               "G 37 1 16 23 1 1 255 255 255 c2")
        # x=16.5 selects phase 2; y=1px border + 11px half-leading + 11px baseline.
        atlas = "7 18 atlas 1 0 11" + "".join(f" G 37 1 0 0 1 1 0 0 0 c{n}" for n in range(4))
        self.assertEqual(evaluate.compare(case, [("ok", ink), ("ok", atlas)])["status"], "passed")
        for bad in (ink.replace("16 23", "16 22"), ink.replace("c2", "c1"), ink.replace("255 255 255", "0 0 0")):
            self.assertEqual(evaluate.compare(case, [("ok", bad), ("ok", atlas)])["status"], "failed")
        with self.assertRaises(ValueError):
            evaluate.compare(case, [("ok", ink), ("ok", atlas.replace("37", "38"))])


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class TileTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        with patch.object(reference_labels, "defaults", return_value=("Example", 16)):
            for name, row in inventory.inventory(folder, names).items():
                if any(reference_tiles.TARGETS.fullmatch(ref) for ref, _ in row["references"]):
                    # Two nested inline diagrams use the same reference but a separate adapter.
                    if adapted := reference.collect(folder / name, row, object()):
                        case, = adapted
                        cls.cases[name] = case

    def test_subject_color_reaches_the_native_panel_but_reference_does_not(self):
        self.assertEqual(len(self.cases), 36)
        for name, case in self.cases.items():
            before = protocol.requests(case)
            changed = deepcopy(case)
            first = list(changed["identities"][0][0])
            first[1] = 0xff0000
            changed["identities"][0][0] = first
            self.assertNotEqual(protocol.requests(changed), before, name)
            changed = dict(case, expected=[], tile_controls=[])
            self.assertEqual(protocol.requests(changed), before, name)
            self.assertTrue(all(q.startswith("panel tiles ") for q in before[:len(case["boxes"])]), name)

    def test_wrong_fill_or_border_must_fail_even_if_the_boxes_are_exact(self):
        case = self.cases["css-flexbox-row-reverse-wrap.html"]
        layout = "0 0 34 94 17 47 15 45 17 2 15 45 2 47 15 45 2 2 15 45"
        ink = ("5 B 2 0 0 34 94 0 0 0 R 17 47 15 45 0 0 255 R 17 2 15 45 255 165 0 "
               "R 2 47 15 45 255 255 0 R 2 2 15 45 128 128 128")

        def compare(draw, bounds=layout):
            return evaluate.compare(case, [("ok", bounds + "| " + draw)])

        self.assertEqual(compare(ink)["status"], "passed")
        for bad in (ink.replace("0 0 255", "0 255 0"), ink.replace("B 2", "B 1")):
            wrong = compare(bad)
            self.assertEqual(wrong["status"], "failed")
            self.assertFalse(wrong["tile_ink"][0]["match"])
        wrong = compare(ink, layout.replace("17 47", "18 47"))
        self.assertTrue(wrong["tile_ink"][0]["match"])
        self.assertEqual(wrong["status"], "failed")
