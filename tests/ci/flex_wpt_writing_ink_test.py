"""Orthogonal panel paint is measured separately from its control."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, inventory, protocol, reference, reference_writing
from flex_wpt_support import writing_ink, writing_ink_control, writing_ink_source


class LayerTests(unittest.TestCase):
    def test_descent_rotates_and_sideways_lr_reverses_inline(self):
        item = dict(stroke=(2, 0), letters="pb", em=20, rtl=False)
        for mode, rect in (("vertical-lr", [2, 2, 4, 20]), ("vertical-rl", [22, 2, 4, 20]),
                           ("sideways-lr", [18, -12, 4, 20]), ("sideways-rl", [22, 2, 4, 20])):
            box = [0, 0, 44, 10]
            self.assertEqual(next(writing_ink_control.glyphs(dict(item, mode=mode), box)), rect)
            rect[1] = -10 - rect[1]
            self.assertEqual(next(writing_ink_control.glyphs(dict(item, mode=mode, rtl=True), box)), rect)
        item.update(mode="horizontal-tb")
        self.assertEqual(list(writing_ink_control.glyphs(item, [0, 0, 10, 44])),
                         [[2, 18, 20, 4], [2, 22, 20, 20]])

    def test_glyph_and_border_are_independent_assertions(self):
        item = dict(stroke=(2, 0), fill=255, letters="p", em=20, rtl=False, mode="horizontal-tb")
        host = dict(stroke=(2, 255), items=[item])
        frames = [[0, 0, 50, 50], [10, 10, 10, 24]]
        colors, glyph = writing_ink_control.layers(host, frames)
        def verdict(color=colors, shape=glyph):
            return writing_ink.panel(host, host, frames, [color, shape])
        self.assertTrue(verdict()["match"])
        moved = verdict(shape="1 R 12 12 20 4 0 0 0")
        self.assertFalse(moved["ahem"]["match"])
        self.assertTrue(moved["boxes"]["match"])
        self.assertFalse(moved["match"])
        recolored = verdict(color=colors.replace("0 0 255", "1 2 3"))
        self.assertFalse(recolored["boxes"]["match"])
        self.assertTrue(recolored["ahem"]["match"])
        for omitted in ["0", "", "1 R 12 28 20 4 1 2 3", "1 R nan 28 20 4 0 0 0"]:
            with self.assertRaises(ValueError):
                verdict(shape=omitted)

    def test_unknown_shapes_are_not_squares(self):
        with self.assertRaises(ValueError):
            writing_ink_source.describe({"style": {"border": "2px solid purple"}},
                                       [{"style": {"font": "12px Ahem"}, "text": "x"}])


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class WritingInkTests(unittest.TestCase):
    def test_control_sizes_and_letters_are_not_inputs(self):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cases = [reference.collect(folder / path, row)[0] for path, row in inventory.inventory(folder, names).items()
                 if reference_writing.TARGET.fullmatch(path)]
        self.assertEqual(len(cases), 8)
        for case in cases:
            requests = protocol.requests(case)
            self.assertEqual(len(requests), 4)
            self.assertTrue(all(line.startswith("panel writing ") for line in requests))
            edited = deepcopy(case)
            edited.update(expected=[], writing_controls=[])
            self.assertEqual(protocol.requests(edited), requests)
            edited["surface"]["writing"][0]["items"][0]["letters"] = "bbc"
            self.assertNotEqual(protocol.requests(edited), requests)
