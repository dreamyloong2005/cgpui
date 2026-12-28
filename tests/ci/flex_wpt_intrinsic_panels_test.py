"""Native content clips and layered writing-mode block paint."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference, reference_min_resources


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox source")
class IntrinsicPanels(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        label = "flexbox-flex-direction-column-percentage-ignored.html"
        blocks = "flexbox-writing-mode-016.html"
        with patch.object(reference_min_resources, "defaults", return_value=("Times New Roman", 16)):
            cls.label, = reference.collect(folder / label, rows[label], object())
        cls.blocks, = reference.collect(folder / blocks, rows[blocks])

    def test_unpositioned_inputs_only(self):
        for case, key in ((self.label, "line_runs_controls"), (self.blocks, "basis_controls")):
            changed = dict(case, expected=[], **{key: []})
            self.assertEqual(protocol.requests(case), protocol.requests(changed))
        queries = protocol.requests(self.label)
        self.assertIn("height_percent 1", queries[0])
        self.assertTrue(queries[0].startswith("panel scroll_text 0 "))
        self.assertNotIn("height_percent", " ".join(queries[1:]))
        self.assertTrue(all(q.startswith("panel glyph ") for q in queries[2:]))
        self.assertEqual(len(queries), 8)

    def test_innermost_paint_is_observed_not_assumed(self):
        case = deepcopy(self.blocks)
        self.assertEqual(len(case["basis_controls"]), 24)
        for field in ("boxes", "expected", "basis_controls"):
            case[field] = case[field][:1]
        case["surface"]["basis"] = case["surface"]["basis"][:1]
        data = ("0 0 16 19 2 2 12 15 3 6 6 6|3 0 0 16 19 B 2 8388736 16711680 "
                "2 2 12 15 B 1 16776960 32896 3 6 6 6 B 1 0 16761035")
        self.assertEqual(evaluate.compare(case, [("ok", data)])["status"], "passed")
        case["basis_controls"][0]["items"][2]["fill"] = 0x123456
        self.assertEqual(evaluate.compare(case, [("ok", data)])["status"], "failed")
        with self.assertRaises(ValueError):
            evaluate.compare(case, [("ok", data.split(" 3 6 6 6 B")[0])])

    def test_hidden_ink_and_device_clip_are_both_required(self):
        case = deepcopy(self.label)
        case["surface"]["line_runs"][0]["text"] = "a"
        case["line_runs_controls"][0]["text"] = "a"
        header = "0 0 0 784 10 0 0 784 16|1 C 0 0 784 10 "
        glyph = "G 61 1 0 9 1 2 0 0 0 ffff"
        atlas = "4 8 16 atlas 1 0 0 " + " ".join([glyph]*4)
        def check(raw):
            return evaluate.compare(case, [("ok", raw), ("ok", "0 0 8 16"), ("ok", atlas)])
        self.assertEqual(check(header+glyph)["status"], "passed")
        self.assertEqual(check(header.replace("784 10 ", "784 11 ", 1)+glyph)["status"], "failed")
        altered = check(header + glyph.replace("ffff", "ff01"))
        self.assertEqual(altered["status"], "failed")
        ink, = altered["line_runs_ink"]
        self.assertEqual(ink["actual_sha256"], ink["control_sha256"])
        self.assertNotEqual(ink["full_sha256"], ink["control_full_sha256"])


if __name__ == "__main__":
    unittest.main()
