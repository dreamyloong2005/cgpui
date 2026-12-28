"""Native generated labels, whitespace and image evidence must not be interchangeable."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference_runs, row_ink_atlas


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class GeneratedInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        with patch.object(reference_runs, "defaults", return_value=("Example", 16)):
            for name, row in inventory.inventory(folder, names).items():
                if reference_runs.TARGET.fullmatch(name):
                    ref = row["references"][0][0]
                    case, = reference_runs.collect(folder / name, row, ref, None)
                    cls.cases[Path(name).stem.removeprefix("flexbox-")] = case

    def test_geometry_and_control_brushes_never_enter_subject_requests(self):
        self.assertEqual(len(self.cases), 7)
        self.assertEqual(sum(len(c["generated_controls"]) for c in self.cases.values()), 30)
        for case in self.cases.values():
            query = protocol.requests(case)
            self.assertTrue(query[0].startswith("panel generated "))
            self.assertEqual(query, protocol.requests(dict(case, generated_controls=[], expected=None)))

    def test_preserved_spaces_are_shaped_as_part_of_the_run(self):
        case = self.cases["whitespace-handling-002"]
        masks = [q for q in protocol.requests(case) if q.startswith("panel glyph ")]
        self.assertEqual(len(masks), 9)
        self.assertIn("text_char_0 32", masks[2])
        self.assertIn("text_char_7 32", masks[2])

    def test_empty_atlas_masks_are_only_allowed_for_identified_spaces(self):
        atlas = "atlas 2 0 0 5 0" + " G 2061 2 0 0 1 1 0 0 0 00 0 0 1 1 0 0 0 ff" * 4
        self.assertIn("G 2061 2", row_ink_atlas.word(atlas, " a", 0, 0, text_spaces=True))
        with self.assertRaises(ValueError):
            row_ink_atlas.word(atlas, " a", 0, 0)
        with self.assertRaises(ValueError):
            row_ink_atlas.word(atlas.replace("2061", "6161"), "aa", 0, 0, text_spaces=True)

    def test_intrinsic_images_are_pinned_on_both_sides(self):
        case = self.cases["whitespace-handling-001a"]
        self.assertTrue(protocol.requests(case)[2].startswith("panel figure "))
        for side in (case["surface"]["generated"], case["generated_controls"]):
            self.assertEqual([i["resource"]["size"] for i in side[2][1:]], [[16, 16]] * 2)

    def test_uniform_image_stretches_to_css_box_without_changing_asset_size(self):
        case = deepcopy(self.cases["whitespace-handling-001b"])
        for key in ("boxes", "expected", "generated_controls"):
            case[key] = case[key][2:]
        case["surface"]["generated"] = case["surface"]["generated"][2:]
        raw = ("0 0 202 102 31 1 40 100 131 1 40 100 | 3 0 0 202 102 B 1 255 -1 "
               "31 1 40 100 I 1 16 16 131 1 40 100 I 1 16 16")
        result = evaluate.compare(case, [("ok", raw)])
        self.assertEqual(result["status"], "passed")
        self.assertEqual(result["generated_ink"][0]["images"][1]["bounds"], [131, 1, 40, 100])
        with self.assertRaisesRegex(ValueError, "different figure texture"):
            evaluate.compare(case, [("ok", raw.replace("16 16", "40 100"))])

    def test_zero_height_strip_requires_absent_ink(self):
        case = deepcopy(self.cases["whitespace-in-flexitem-001"])
        for key in ("boxes", "expected", "generated_controls"):
            case[key] = case[key][:1]
        case["surface"]["generated"] = case["surface"]["generated"][:1]
        raw = "0 0 784 0 377 0 30 0|"
        result = evaluate.compare(case, [("ok", raw + "0")])
        self.assertEqual(result["status"], "passed")
        self.assertEqual(result["generated_ink"][0]["rectangles"], [])
        result = evaluate.compare(case, [("ok", raw + "1 R 377 0 30 1 250 128 114")])
        self.assertEqual(result["max_difference"], 0)
        self.assertEqual(result["status"], "failed")


if __name__ == "__main__":
    unittest.main()
