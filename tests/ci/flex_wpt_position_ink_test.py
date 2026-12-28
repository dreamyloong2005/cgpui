"""Paint is required in addition to the existing positioned-layout checks."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, position, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned WPT")
class PositionInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        for name, row in inventory.inventory(folder, names).items():
            cases = position.collect(folder / name, row)
            if cases:
                cls.cases[Path(name).stem] = cases[0]

    def test_position_queries_are_painted_without_reference_fields(self):
        selected = [c for c in self.cases.values() if c.get("paint_position")]
        self.assertEqual(len(selected), 48)
        self.assertEqual(sum(len(c["boxes"]) for c in selected), 212)
        for case in selected:
            original = protocol.requests(case)
            if "position_items" in case:
                self.assertTrue(original[0].startswith("panel self "))
            else:
                self.assertTrue(all(q.startswith("position ") for q in original))
            changed = deepcopy(case)
            changed["expected"] = changed["position_controls"] = None
            self.assertEqual(protocol.requests(changed), original)

    def test_exact_layout_alone_cannot_certify_a_green_square(self):
        case = self.cases["position-absolute-006"]
        original = protocol.requests(case)
        changed = deepcopy(case)
        changed["layers"][0]["colors"][1]["fill"] = 0xff0000
        self.assertNotEqual(protocol.requests(changed), original)
        layout = "0 0 100 100 0 0 100 100"
        with self.assertRaises(ValueError):
            evaluate.compare(case, [("ok", layout)])
        red = "0 0 100 100 16711680 0 -1 1"
        green = "0 0 100 100 32768 0 -1 1"
        def check(commands):
            text = layout + " | " + str(len(commands)) + " " + " ".join(commands)
            return evaluate.compare(case, [("ok", text)])
        correct = check([red, green])
        self.assertEqual(correct["status"], "passed")
        for commands in ([green, red], [red, red], [red], [red, green.replace("100 32768", "99 32768")]):
            wrong = check(commands)
            self.assertEqual(wrong["status"], "failed")
            self.assertEqual(wrong["differing_pixels"], 0)
            self.assertGreater(wrong["position_ink"]["differing_pixels"], 0)
        for commands in ([], [red, "0 0 100 100 32768 0 -1 nan"], [green + " 0"]):
            with self.assertRaises(ValueError):
                check(commands)

    def test_missing_dynamic_relayout_not_hidden_by_correct_paint(self):
        case = self.cases["dynamic-align-self-001"]
        self.assertTrue(protocol.requests(case)[0].startswith("position relayout "))
        value = "0 0 200 200 0 100 100 100 | 2 0 0 100 100 16711680 0 -1 1 0 0 100 100 32768 0 -1 1"
        result = evaluate.compare(case, [("ok", value)])
        self.assertEqual(result["status"], "failed")
        self.assertEqual(result["differing_pixels"], 20000)
        self.assertTrue(result["position_ink"]["match"])

    def test_outer_dotted_group_uses_reference_color_and_opacity(self):
        original = self.cases["flex-abspos-align-self-safe-outer-cb-001.tentative"]
        case = dict(original, **{k: original[k][:1] for k in ("boxes", "signature", "expected", "position_controls")})
        outer, panel, item = (" ".join(map(str, r)) for r in case["expected"][0])
        stream = (f"{outer} {panel} {item} | 3 {outer} -1 3 255 1 "
                  f"{panel} -1 3 0 1 {item} 16776960 2 8388736 0.5")
        self.assertEqual(evaluate.compare(case, [("ok", stream)])["status"], "passed")
        altered = deepcopy(case)
        altered["position_controls"][0][-1]["fill"] = 0x0000ff
        self.assertEqual(protocol.requests(case), protocol.requests(altered))
        for data, value in ((altered, stream), (case, stream[:-3] + "1")):
            result = evaluate.compare(data, [("ok", value)])
            self.assertEqual(result["status"], "failed")
            self.assertFalse(result["position_ink"]["match"])

