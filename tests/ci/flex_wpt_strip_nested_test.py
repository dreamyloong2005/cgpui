"""Observe nested strips independently from authored references and old geometry."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference
from flex_wpt_support import reference_classic, reference_gutters, reference_strips


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class NestedInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        with patch.object(reference_classic, "defaults", return_value=("Example", 16)):
            for name, row in inventory.inventory(folder, names).items():
                if name.startswith("flexbox-justify-content-") or not any(
                        a.TARGET.fullmatch(name) for a in (reference_strips, reference_gutters, reference_classic)):
                    continue
                checks = reference.collect(folder / name, row, object())
                if checks and checks[0].get("comparison") == "strip-border-boxes":
                    cls.cases[Path(name).stem] = checks[0]

    def test_all_nested_queries_exclude_private_controls(self):
        self.assertEqual((len(self.cases), sum(len(c["boxes"]) for c in self.cases.values())), (27, 126))
        for name, case in self.cases.items():
            lines = protocol.requests(case)
            self.assertTrue(all(q.startswith("panel nested ") for q in lines[:len(case["boxes"])]), name)
            self.assertTrue(all(q.startswith("panel glyph ") for q in lines[len(case["boxes"]):]))
            changed = dict(deepcopy(case), expected=[], strip_controls=[], row_controls=[], flow=None)
            self.assertEqual(protocol.requests(changed), lines)

    def test_independent_control_spacer_is_not_split_into_test_tiles(self):
        case = self.cases["flexbox-basic-block-horiz-001"]
        panel = case["strip_controls"][4]
        self.assertEqual([rect for rect, (rgb, _) in panel if rgb == "purple"], [[171, 1, 30, 15]])
        self.assertEqual(len(case["boxes"][4]["children"][1]["children"]), 2)

    def test_real_words_and_ahem_foreground_are_inputs(self):
        words = protocol.requests(self.cases["flexbox_order-box"])
        self.assertEqual(len(words), 5)
        self.assertIn("run_ink 32768", protocol.requests(self.cases["flexbox_flex-none-wrappable-content"])[0])
        self.assertIn("text_cell_0 32768", protocol.requests(self.cases["flexbox_direction-row-reverse"])[0])

    def test_percentage_children_and_zero_width_table_still_need_draws(self):
        panel = self.cases["flexbox-mbp-horiz-004"]
        line = protocol.requests(panel)[0]
        self.assertIn("padding_percent_top 8", line)
        self.assertIn("width_percent 100", line)
        table = self.cases["flexbox_stf-table-singleline"]
        bounds = " ".join(str(x) for rect in table["expected"][0] for x in rect)
        draw = "R 0 16 96 16 0 0 0 "
        with self.assertRaises(ValueError):
            evaluate.compare(table, [("ok", bounds + "|1 " + draw)])
        self.assertEqual(protocol.requests(table)[0].count("run_ink 0"), 5)
        for y, status in ((16, "passed"), (32, "failed")):
            stream = " ".join(f"R {x} {y} 96 16 0 0 0" for x in range(0, 480, 96))
            out = evaluate.compare(table, [("ok", bounds + "|5 " + stream)])
            self.assertEqual((out["status"], out["max_difference"]), (status, 0))


class StrokeInk(unittest.TestCase):
    def setUp(self):
        side = {"left": [2, "dotted", "black"], "right": [3, "dashed", "black"]}
        item = ("green", side)
        self.case = dict(kind="reftest", comparison="strip-border-boxes", boxes=[dict(children=[{}])],
                         flow=dict(origin=[8, 608], gaps=[0], size=[800, 600]),
                         surface=dict(strips=True, nested=[[dict(paint=(None, {})), dict(paint=item)]]),
                         expected=[[[0, 0, 20, 20], [0, 0, 20, 20]]],
                         strip_controls=[[[[0, 0, 20, 20], deepcopy(item)]]])
        self.paint = "3 R 0 0 20 20 0 128 0 R 17 0 3 20 0 0 0 R 0 0 2 20 0 0 0"

    def check(self, paint, width=20):
        return evaluate.compare(self.case, [("ok", f"0 0 20 20 0 0 {width} 20 |" + paint)])

    def test_whole_document_and_geometry_are_separate_gates(self):
        self.assertEqual(self.check(self.paint)["status"], "passed")
        shifted = self.check(self.paint.replace("R 17", "R 16"))
        self.assertEqual(shifted["status"], "failed")
        self.assertFalse(shifted["strip_ink"][0]["match"])
        self.assertEqual(shifted["viewport_ink"]["differing_pixels"], 0)
        self.assertGreater(shifted["document_ink"]["differing_pixels"], 0)
        layout = self.check(self.paint, 19)
        self.assertEqual((layout["status"], layout["max_difference"]), ("failed", 1))
        self.assertTrue(layout["strip_ink"][0]["match"])

    def test_panel_pattern_not_inferred_from_its_reference(self):
        original = protocol.requests(self.case)
        self.case["strip_controls"][0][0][1][1]["left"][1] = "solid"
        self.assertEqual(original, protocol.requests(self.case))
        self.assertEqual(self.check(self.paint)["status"], "failed")
        with self.assertRaises(ValueError):
            self.check(self.paint.split(" R 0 0 2 ")[0])


if __name__ == "__main__":
    unittest.main()
