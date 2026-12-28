"""Scroll offsets and reference decorations belong exclusively to the match page."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, flow_scroll, inventory, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox sources")
class MatrixInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        cls.groups = [flow_scroll.collect(folder / name, rows[name])
                      for name in ("scrollbars.html", "scrollbars-auto.html", "scrollbars-no-margin.html")]

    def test_control_mutations_do_not_enter_queries(self):
        for case, *metrics in self.groups:
            self.assertEqual(len(metrics), 24)
            self.assertEqual(len(case["scroll_matrix_controls"]), len(metrics))
            queries = protocol.requests(case)
            self.assertEqual(queries, protocol.requests(dict(case, expected=None, scroll_matrix_controls=[])))
            self.assertTrue(all(q.startswith("panel scroll_matrix ") for q in queries[:24]))
            self.assertTrue(all(q.startswith("panel glyph ") for q in queries[24:]))

    def test_authored_border_reaches_the_original_subject(self):
        case = deepcopy(self.groups[0][0])
        before = protocol.requests(case)
        case["surface"]["scroll_matrix"][0]["items"][1]["border"][1] = 0x112233
        after = protocol.requests(case)
        self.assertNotEqual(before[0], after[0])
        self.assertEqual(before[1:], after[1:])

    def test_reverse_scroll_is_signed_and_clamped_to_content(self):
        from flex_wpt_support.scroll_matrix_ink_control import placement
        for (case, *_), span in zip(self.groups, (20, 20, 2), strict=True):
            plans = case["scroll_matrix_controls"]
            offsets = [placement(p)[1] for p in plans]
            self.assertEqual(offsets.count([0, 0]), 12)
            self.assertEqual(offsets[6], [span, 0])
            self.assertEqual(offsets[9], [-span, 0])
            self.assertEqual(offsets[18], [0, span])
            self.assertEqual(offsets[19], [-span, 0])
            self.assertEqual(placement(dict(plans[6], delta={"Left": 1}))[1], [1, 0])
            self.assertEqual(placement(dict(plans[9], delta={"Left": 1}))[1], [0, 0])

    def test_native_clips_must_match_the_inner_border_box(self):
        from flex_wpt_support.scroll_matrix_ink_stream import borders
        case = self.groups[0][0]
        root, *leaves = case["expected"][0]
        frames = [root, *(r for leaf in leaves for r in (leaf, [0, 0, 0, 0]))]
        panel = case["surface"]["scroll_matrix"][0]
        stream = "104 44 4 0 0 104 44 B 2 16711680 -1 0"
        stream += "".join(f" {x} 5 34 34 B 2 255 -1 1 2 2 100 40" for x in (5, 45, 85))
        rects, clip = borders(panel, frames, stream)
        self.assertEqual(clip, [2, 2, 100, 40])
        self.assertEqual(max(x+w for x, _, w, _, rgb in rects if rgb == 255), 102)
        with self.assertRaisesRegex(ValueError, "incorrect matrix client clip"):
            borders(panel, frames, stream.replace("2 2 100 40", "2 2 101 40"))

    def test_clipped_digit_is_compared_by_coverage_inside_the_scrollport(self):
        from flex_wpt_support.scroll_matrix_ink_stream import image
        def pixels(mask):
            return image([0, 0, 8, 8], [dict(text="1")], [[0, 0, 8, 1, 255]],
                         [1., 1., 6., 6.], "1 G 31 1 6 2 2 1 0 0 0 " + mask)[0]
        self.assertEqual(pixels("ffff"), pixels("ff00"))
        self.assertNotEqual(pixels("ffff"), pixels("00ff"))


if __name__ == "__main__":
    unittest.main()
