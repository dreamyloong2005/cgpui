"""Intrinsic labels must match independently placed, subpixel atlas masks."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference, reference_labels, row_ink_atlas


class Atlas(unittest.TestCase):
    def setUp(self):
        self.probe = "atlas 2 0 0.4 0.65 0.4" + "".join(
            f" G 5859 2 0 0 1 1 0 0 0 a{i} 0 0 1 1 0 0 0 b{i}" for i in range(4))

    def test_subpixel_phase_and_pixel_carry_are_per_glyph(self):
        glyphs = row_ink_atlas.word(self.probe, "XY", 2.3, 5.25).split()
        self.assertEqual(glyphs[:3], ["G", "5859", "2"])
        self.assertEqual((glyphs[10], glyphs[18]), ("a1", "b0"))
        self.assertEqual([float(glyphs[i]) for i in (3, 4, 11, 12)], [2, 6, 3, 6])

    def test_partial_unrelated_and_empty_atlases_are_errors(self):
        for value in (self.probe[:-3], self.probe.replace("5859", "5958", 1),
                      self.probe.replace("a3", "00"), self.probe + " 1"):
            with self.assertRaises(ValueError):
                row_ink_atlas.word(value, "XY", 2.3, 5.25)

    def test_paint_and_geometry_must_both_pass(self):
        panel = dict(fill=-1, border=False, items=[dict(text="XY", fill=-1, left=0)])
        case = dict(kind="reftest", comparison="intrinsic-label-border-boxes",
                    boxes=[dict(children=[{}]), dict(measure_text=True)],
                    expected=[dict(style={"width": "10px"}, items=[dict(display="block", probe=0)], order=[0])],
                    surface=dict(labels=[panel]), row_controls=[panel])
        source = "0 0 10 5 0 0 3 5 | 1 G 5859 2 0 0 1 1 0 0 0 a0 0 0 1 1 0 0 0 b3"

        def compare(ink=source, width=3):
            return evaluate.compare(case, [("ok", ink), ("ok", f"0 0 {width} 5"), ("ok", self.probe)])

        self.assertEqual(compare()["status"], "passed")
        self.assertEqual(compare(ink=source.replace("b3", "b0"))["status"], "failed")
        mismatch = compare(width=4)
        self.assertTrue(mismatch["row_ink"][0]["match"])
        self.assertEqual(mismatch["status"], "failed")

    @unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "needs pinned WPT tree")
    def test_anchors_rtl_and_paragraphs_use_only_font_and_text_probes(self):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        with patch.object(reference_labels, "defaults", return_value=("Example", 16)), \
             patch("flex_wpt_support.reference_rows.defaults", return_value=("Example", 16)), \
             patch("flex_wpt_support.reference_order.defaults", return_value=("Example", 16)):
            for name in ("flexbox_align-items-flexend.html", "flexbox_rtl-flow.html",
                         "order/order-with-row-reverse.html", "order/order-with-column-reverse.html"):
                case, = reference.collect(folder / name, rows[name], object())
                queries = protocol.requests(case)
                self.assertTrue(queries[0].startswith("panel labels "))
                words = queries[len(case["boxes"]):]
                self.assertEqual(len(words), len(case["boxes"][0]["children"]))
                for word in words:
                    self.assertTrue(word.startswith("panel glyph ") and word.endswith(" atlas"))
                    self.assertNotIn("width", word)
                    self.assertNotIn("height", word)
                other = deepcopy(case)
                other.update(expected=[], row_controls=[])
                self.assertEqual(protocol.requests(other), queries)


if __name__ == "__main__":
    unittest.main()
