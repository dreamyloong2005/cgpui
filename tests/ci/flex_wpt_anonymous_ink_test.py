"""Check actual text coverage after an intervening anonymous span changes."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import anonymous, evaluate, panel_evidence


class AnonymousInk(unittest.TestCase):
    joined = "1 G 412042 3 1 1 1 1 0 0 0 ff 2 1 1 1 0 0 0 00 3 1 1 1 0 0 0 ff"
    split = "2 G 41 1 1 1 1 1 0 0 0 ff G 42 1 1 11 1 1 0 0 0 ff"

    def observe(self, split=False, change=None):
        case = dict(kind="runs", expected=["A", "B"] if split else ["A B"], column=split,
                    text=["A ", "B"], action="remove", spans="S")
        bounds = "41 0 0 10 10;42 0 10 10 10" if split else "412042 0 0 20 10"
        source = self.split if split else self.joined
        if change:
            source = source.replace(*change, 1)
        stream = "|".join((bounds, source, self.joined, self.split))
        result = evaluate.compare(case, [("ok", stream)])
        self.assertEqual(result["actual"], case["expected"])
        return dict(case, **result)

    def test_coverage_and_reference_separation(self):
        for split in (False, True):
            case = self.observe(split)
            self.assertEqual(case["status"], "passed")
            self.assertEqual(panel_evidence.panel_method(case, True), "native-panel")
            self.assertEqual(panel_evidence.panel_method(dict(case, runs_ink={}), True), "non-pixel")
            self.assertEqual(anonymous.request(case), anonymous.request(dict(case, expected=["wrong"])))

    def test_geometry_cannot_mask_paint_changes(self):
        for split in (False, True):
            self.assertEqual(self.observe(split, ("0 0 0 ff", "255 0 0 ff"))["status"], "failed")
        changed = self.observe(True, ("1 11 1 1", "1 12 1 1"))
        self.assertEqual(changed["status"], "failed")
        self.assertEqual(changed["bounds"], self.observe(True)["bounds"])

    def test_missing_stream_fails_closed(self):
        with self.assertRaises(ValueError):
            evaluate.compare(dict(kind="runs", expected=["A"]), [("ok", "41 0 0 10 10")])


if __name__ == "__main__":
    unittest.main()
