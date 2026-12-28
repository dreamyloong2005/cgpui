"""Keep the independent classic strips distinct even when geometry agrees."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import classic_ink, classic_ink_control, corpus, evaluate, inventory, protocol, reference_classic


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class ClassicInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        with patch.object(reference_classic, "defaults", return_value=("Example", 16)):
            for name, row in inventory.inventory(folder, names).items():
                if not reference_classic.TARGET.fullmatch(name):
                    continue
                ref = row["references"][0][0]
                case, = reference_classic.collect(folder / name, row, ref, None)
                if case.get("comparison", "").startswith("classic-"):
                    cls.cases[name[8:-5]] = case

    def test_reference_changes_cannot_change_native_queries(self):
        self.assertEqual(len(self.cases), 19)
        for case in self.cases.values():
            query = protocol.requests(case)
            self.assertTrue(query[0].startswith("panel classic "))
            self.assertEqual(query, protocol.requests(dict(case, classic_controls=[], expected=None)))

    def test_inline_generated_and_collapsed_words(self):
        for name, n in (("inline", 1), ("generated-nested-flex", 1),
                        ("visibility-collapse-line-wrapping", 4), ("object", 16)):
            case = self.cases[name]
            self.assertEqual(sum(s.startswith("panel glyph ") for s in protocol.requests(case)), n, name)

    def test_pixel_mismatch_fails_even_if_geometry_matches(self):
        case = deepcopy(self.cases["margin"])
        raw = "0 0 752 64|1 R 0 0 752 64 0 0 0|0"
        good = evaluate.compare(case, [("ok", raw)])
        self.assertEqual(good["status"], "passed")
        bad = evaluate.compare(case, [("ok", raw.replace("64 0 0 0", "64 0 90 0"))])
        self.assertEqual(bad["max_difference"], 0)
        self.assertFalse(bad["classic_ink"][0]["match"])
        self.assertEqual(bad["status"], "failed")

    def test_missing_masks_are_rejected(self):
        case = self.cases["inline"]
        with self.assertRaises(ValueError):
            evaluate.compare(case, [("ok", "0 0 10 14 0 0 10 14|1 R 0 0 10 14 255 255 0|0"),
                                    ("ok", "0 0 10 14")])

    def test_object_clip_must_exist_and_round_outward(self):
        glyph = "G 61 1 0 0 4 1 0 0 0 11223344"
        self.assertEqual(classic_ink_control._mask(glyph, [1.2, 0, 1.3, 1]),
                         "G 61 1 0 0 4 1 0 0 0 00223300")
        with self.assertRaisesRegex(ValueError, "wrong native label clip"):
            classic_ink._actual("1 R 0 0 4 1 0 0 0", "1 0 " + glyph, [("a", True)])

    def test_collapsed_red_filler_is_unpainted_not_removed(self):
        case = self.cases["visibility-collapse"]
        surface, = case["surface"]["classic"]
        self.assertEqual(surface[2], dict(fill=0xff0000, edge=-1))
        self.assertEqual(len(case["boxes"][0]["children"]), 3)
        self.assertEqual(len(case["classic_controls"][0]), 3)
        self.assertIn("visibility:collapse", case["boxes"][0]["children"][1]["style"])


if __name__ == "__main__":
    unittest.main()
