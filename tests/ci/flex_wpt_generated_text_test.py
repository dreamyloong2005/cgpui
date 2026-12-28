"""Original flex and inline labels remain distinct from independent controls."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, generated_ink, inventory, protocol, reference_text_panels


class VisibleOverflow(unittest.TestCase):
    def test_narrow_float_keeps_overflowing_unbreakable_ink(self):
        box = dict(fill=None, edge=None, order=0, ink=0)
        items = [box, dict(box, text="B")]
        root = [0, 0, 5, 20]
        frame = [root, [1, 1, 13, 10]]
        glyph = "1 G 42 1 13 5 1 1 0 0 0 ff"
        probe = "2 13 10 atlas 1 12 4" + " G 42 1 0 0 1 1 0 0 0 ff" * 4
        result = generated_ink._panel(items, items, frame, [root, [1, 1]], glyph, iter([probe]))
        self.assertTrue(result["match"])
        self.assertGreaterEqual(result["viewport"][2], 14)

    def test_invisible_same_color_glyphs_must_still_be_observed(self):
        root = dict(fill=255, edge=None, order=0, ink=255)
        items = [root, dict(root, text="A", fill=None, solid=True)]
        outer = [0, 0, 20, 20]
        background = "R 0 0 20 20 0 0 255"

        def compare(raw):
            return generated_ink._panel(items, [root], [outer, outer], [outer], raw, iter([]))

        glyph = "2 " + background + " G 41 1 2 5 1 1 0 0 255 ff"
        self.assertTrue(compare(glyph)["match"])
        self.assertFalse(compare(glyph.replace("255 ff", "0 ff"))["match"])
        with self.assertRaisesRegex(ValueError, "missing or different"):
            compare("1 " + background)


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class TextInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        with patch.object(reference_text_panels, "defaults", return_value=("Example", 16)):
            for name, row in inventory.inventory(folder, names).items():
                if not name.startswith(("flexbox-", "auto-height")) or not reference_text_panels.TARGET.fullmatch(name):
                    continue
                ref = row["references"][0][0]
                case, = reference_text_panels.collect(folder / name, row, ref, None)
                cls.cases[Path(name).stem.removeprefix("flexbox-")] = case

    def test_text_probes_are_independent_of_control_positions(self):
        self.assertEqual(len(self.cases), 6)
        for case in self.cases.values():
            query = protocol.requests(case)
            self.assertTrue(query[0].startswith("panel generated "))
            self.assertEqual(query, protocol.requests(dict(case, generated_controls=[], expected=None)))

    def test_anonymous_phrases_are_not_broken_into_individual_letters(self):
        case = self.cases["anonymous-items-001"]
        self.assertEqual(sum(q.endswith(" phrase") for q in protocol.requests(case)), 3)
        self.assertEqual([i["text"] for i in case["generated_controls"][0]], ["a a", "b b", "x x"])

    def test_collapse_and_transparent_intrinsic_probes_never_paint_text(self):
        case = self.cases["collapsed-item-baseline-001"]
        self.assertEqual(sum(q.startswith("panel glyph ") for q in protocol.requests(case)), 2)
        self.assertEqual([i[-1]["text"] for i in case["generated_controls"]], ["a", "b"])
        self.assertEqual(case["generated_controls"][0][1]["top"], 5)
        self.assertEqual(len(case["surface"]["generated"][0]), 3)

    def test_nbsp_contributes_measurement_not_glyphs(self):
        case = self.cases["order-only-flexitems"]
        self.assertEqual(sum(q.startswith("panel glyph ") for q in protocol.requests(case)), 3)
        self.assertEqual(len(case["generated_controls"][0]), 5)


if __name__ == "__main__":
    unittest.main()
