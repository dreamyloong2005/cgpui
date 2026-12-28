"""Native auto margins versus the table and fixed-size ring controls."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, flow_margins, flow_margins_source, inventory, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Margins(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        name = "auto-margins-001.html"
        cls.path, cls.row = folder/name, inventory.inventory(folder, names)[name]
        cls.case, = flow_margins.collect(cls.path, cls.row)
        cls.frames = [[[0, 0, 64, 64], [16, 24, 32, 16]], [[0, 0, 64, 64], [24, 16, 16, 32]],
                      [[0, 0, 176, 176], [32, 32, 112, 112], [64, 64, 48, 48]]]

    def test_inputs_are_not_reference_dimensions(self):
        case = self.case
        original = protocol.requests(case)
        self.assertEqual(original, protocol.requests(dict(case, expected=[], checks=[], lines=[])))
        for axis in ("width", "height"):
            self.assertEqual(original[2].count(axis+"_calc_percent 100"), 2)
            self.assertEqual(original[2].count(axis+"_calc_pixels -64"), 2)
        for i in (0, 1):
            self.assertEqual(original[i].count("auto_margin_"), 4)
        self.assertIn("vertical 1", original[1])

    def test_both_writing_modes_use_all_four_margins(self):
        actual = flow_margins.compare(self.case, self.frames)
        self.assertEqual(actual["status"], "passed")
        self.assertEqual(actual["margins"], [[24, 16, 24, 16], [16, 24, 16, 24]])
        self.assertEqual(actual["log"], ["OK: PASS", "Vertical OK: PASS"])
        for panel in (0, 1):
            for axis in (0, 1):
                for end in (True, False):
                    changed = deepcopy(self.frames)
                    host, item = changed[panel]
                    item[axis] = host[axis+2] - item[axis+2] - .5 if end else .5
                    result = flow_margins.compare(dict(self.case, expected=changed), changed)
                    self.assertEqual(result["status"], "failed")
                    self.assertTrue(result["log"][panel].endswith("FAIL"))

    def test_modified_ring_fails_even_when_both_log_entries_pass(self):
        changed = deepcopy(self.frames)
        changed[2][-1][2] += 1
        self.assertEqual(flow_margins.compare(self.case, changed)["status"], "failed")

    def test_different_script_is_not_silently_accepted(self):
        source = flow_margins_source.MarginSheet
        test = source(self.path, self.row["urls"][0])
        ref, _ = self.row["references"][0]
        control = source(self.path.parent / Path(ref).name, ref)
        test.scripts[0] = test.scripts[0].replace(".marginTop", ".marginLeft")
        with self.assertRaises(ValueError):
            flow_margins_source.log(test, control, [n["children"][0] for n in test.roots[:2]])


if __name__ == "__main__":
    unittest.main()
