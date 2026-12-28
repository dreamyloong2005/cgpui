"""Auto-sized containers use independent floating or stacked strip controls."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class SizingInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        cls.cases = {}
        for key in ("horiz", "vert"):
            name = "flexbox-sizing-" + key + "-001.xhtml"
            cls.cases[key], = reference.collect(folder / name, rows[name])

    def test_source_and_control_colors_are_independent(self):
        for name, count in (("horiz", 7), ("vert", 9)):
            case = self.cases[name]
            queries = protocol.requests(case)
            self.assertEqual(len(queries), count)
            self.assertTrue(all(q.startswith("panel strips ") for q in queries))
            self.assertEqual(protocol.requests(dict(case, flow=None, expected=None, strip_controls=None)), queries)
            self.assertEqual(case["flow"]["vertical"], name == "vert")
            changed = deepcopy(case)
            changed["surface"]["shells"][0][1]["top"][2] = "red"
            self.assertEqual(changed["strip_controls"][0][0][1][1]["top"][2], "blue")

    def test_zero_width_item_has_no_ink_but_keeps_its_geometry_check(self):
        case = deepcopy(self.cases["horiz"])
        for key in ("boxes", "identities", "expected", "strip_controls"):
            case[key] = [case[key][4]]
        case["flow"]["gaps"] = [case["flow"]["gaps"][4]]
        case["surface"]["shells"] = [case["surface"]["shells"][4]]
        self.assertEqual(len(case["strip_controls"][0]), 3)  # Border and two visible items.
        raw = ("0 0 22 12 1 1 0 10 1 1 40 10 41 1 10 10 | "
               "3 B 1 0 0 22 12 0 0 255 R 1 1 40 10 128 0 128 R 41 1 10 10 255 165 0")
        def run(line):
            return evaluate.compare(case, [("ok", line)])
        result = run(raw)
        self.assertEqual(result["status"], "passed")
        self.assertEqual(result["strip_ink"][0]["viewport"], [0, 0, 51, 12])
        moved = run(raw.replace("1 1 0 10", "1 1 1 10"))
        self.assertTrue(moved["strip_ink"][0]["match"])
        self.assertEqual(moved["status"], "failed")
        recolored = run(raw.replace("255 165 0", "255 0 0"))
        self.assertEqual(recolored["actual"], result["actual"])
        self.assertEqual(recolored["strip_ink"][0]["differing_pixels"], 100)
        self.assertEqual(recolored["status"], "failed")
