"""Require actual canvas, text and border commands alongside the intrinsic widths."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class BasisInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        cls.cases = {}
        for name, row in rows.items():
            if reference.reference_content.TARGET.fullmatch(name):
                case, = reference.collect(folder / name, row)
                cls.cases[name[-9:-5]] = case

    def test_unchanged_control_independence(self):
        self.assertEqual(len(self.cases), 8)
        for case in self.cases.values():
            requests = protocol.requests(case)
            self.assertTrue(all(q.startswith("panel basis ") for q in requests))
            changed = dict(case, expected=[], basis_controls=[])
            self.assertEqual(requests, protocol.requests(changed))
            self.assertNotIn("border_ink", case["boxes"][0])

    def test_canvas_ink_is_transparent_not_absent(self):
        case = deepcopy(self.cases["003a"])
        for key in ("boxes", "expected", "basis_controls"):
            case[key] = [case[key][3]]
        case["surface"]["basis"] = [case["surface"]["basis"][3]]
        head = "0 0 1 14 0 0 29 14|2 0 0 29 14 B 2 32896 10824234 "
        image = "2 2 25 10 I 1 25 10"
        data = [("ok", head + image)]
        self.assertEqual(evaluate.compare(case, data)["status"], "passed")
        case["basis_controls"][0]["items"][1]["fill"] = 0x123456
        self.assertEqual(evaluate.compare(case, data)["status"], "failed")
        for bad in ("", "2 2 25 10 I 1 26 10", "2 3 25 10 I 1 25 10", "2 2 25 10 I 0 25 10",
                    "nan 2 25 10 I 1 25 10", image + " 0"):
            with self.assertRaises(ValueError):
                evaluate.compare(case, [("ok", head + bad)])

    def test_shifted_or_missing_inline_ink_fails_even_with_unchanged_boxes(self):
        case = deepcopy(self.cases["001a"])
        case["boxes"] = [dict(children=[{}])]
        case["expected"] = [[[0, 0, 40, 40], [4, 4, 34, 4]]]
        for panels in (case["surface"]["basis"], case["basis_controls"]):
            panels[:] = [dict(items=panels[0]["items"][:2])]
        head = ("0 0 40 40 4 4 34 4|4 0 0 40 40 B 2 8388736 -1 "
                "4 4 34 4 B 2 32896 -1 6 6 10 10 R 0 ")
        def at(x):
            return evaluate.compare(case, [("ok", head + f"{x} 6 10 10 R 0")])
        self.assertEqual(at(26)["status"], "passed")
        moved = at(27)
        self.assertEqual((moved["status"], moved["max_difference"]), ("failed", 0))
        with self.assertRaises(ValueError):
            evaluate.compare(case, [("ok", head.replace("|4 ", "|3 "))])

    def test_zero_cross_size_keeps_visible_unbreakable_glyph(self):
        from flex_wpt_support import basis_ink_control
        def cells(key):
            case = self.cases[key]
            _, _, ahem = basis_ink_control.compose(case["basis_controls"][2], case["expected"][2])
            return [r["bounds"] for r in ahem[:2]]
        self.assertEqual(cells("001a"), [[6, 6, 10, 10], [26, 6, 10, 10]])
        self.assertEqual(cells("002a"), [[6, 6, 10, 10], [6, 16, 10, 10]])


if __name__ == "__main__":
    unittest.main()
