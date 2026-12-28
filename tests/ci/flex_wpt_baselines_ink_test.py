"""Exercise baseline paint through the public transport and comparator."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference, reference_labels


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class BaselinesInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)

        def css(fixtures, _browser):
            fixtures[0]["nodes"][0]["default_family"] = "Example"
            return [[{"padding-left": "16px"}]]

        cls.cases = {}
        with patch.object(reference_labels, "computed_styles", side_effect=css):
            browser = object()
            for name, row in rows.items():
                if reference.reference_baseline.TARGET.fullmatch(name):
                    case, = reference.collect(folder / name, row, browser)
                    cls.cases[name.removeprefix("flexbox-baseline-")] = case

    def test_controls_never_in_native_queries(self):
        self.assertEqual(len(self.cases), 16)
        for case in self.cases.values():
            lines = protocol.requests(case)
            self.assertTrue(all(q.startswith("panel baselines ") for q in lines[:len(case["expected"])]))
            self.assertEqual(lines, protocol.requests(dict(case, baselines_controls=[], expected=[])))

    def test_hidden_items_keep_their_layout_but_not_their_atlas(self):
        case = self.cases["multi-line-horiz-001.html"]
        self.assertEqual([len(b["children"][1]["children"]) for b in case["boxes"][:3]], [4]*3)
        self.assertEqual([sum(p["visible"]) for p in case["surface"]["baselines"]], [2]*3)
        self.assertEqual(sum(q.startswith("panel glyph ") for q in protocol.requests(case)), 6)

    def test_empty_controls_check_native_border_and_fill(self):
        case = self.cases["empty-001a.html"]
        boxes = [(1, 112, 16, 16), (1, 92, 16, 36), (1, 92, 36, 36),
                 (1, 106, 22, 22), (1, 108, 16, 20), (3, 106, 16, 20)]
        strokes = ["", "", "", " B 3 1 106 22 22 0 0 0", " R 1 124 16 4 0 0 0", " R 3 122 16 4 0 0 0"]
        data = []
        for box, stroke in zip(boxes, strokes, strict=True):
            rect = " ".join(map(str, box))
            data.append(("ok", f"0 0 784 128.2 0 0 1 128 {rect}|{1+bool(stroke)} R {rect} 128 0 128{stroke}"))
        self.assertEqual(evaluate.compare(case, data)["status"], "passed")
        control = deepcopy(case)
        control["baselines_controls"][1]["fill"] = 0x123456
        self.assertEqual(evaluate.compare(control, data)["status"], "failed")
        data[4] = ("ok", data[4][1].replace("R 1 124", "R 1 123"))
        self.assertEqual(evaluate.compare(case, data)["status"], "failed")
        data[4] = ("ok", data[4][1].split(" R 1 123")[0].replace("|2 ", "|1 "))
        with self.assertRaisesRegex(ValueError, "paint count"):
            evaluate.compare(case, data)

    def test_independent_control_word_order_and_absolute_run(self):
        case = self.cases["multi-item-vert-001b.html"]
        first, second = case["baselines_controls"]
        self.assertEqual([i["text"] for i in first["items"]], ["c", "b"])
        self.assertEqual([i["ahem"] for i in second["items"]], [10, 20])
        target = self.cases["single-item-001a.html"]["baselines_controls"][-1]
        self.assertEqual(target["items"][0]["absolute"], [4, 4])
        self.assertEqual(target["items"][0]["text"], "abs")


if __name__ == "__main__":
    unittest.main()
