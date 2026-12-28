"""Digests alone cannot stand in for missing content, even on blank strips."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support.panel_evidence import panel_method


class PanelContent(unittest.TestCase):
    pair = dict(actual_sha256="a"*64, control_sha256="a"*64, match=True)

    def test_basis_canvas_and_words_need_observations_on_each_side(self):
        definition = dict(items=[dict(resource={}), dict(text="X X")])
        image = dict(kind="image", bounds=[0, 0, 20, 10], size=[20, 10], source="canvas", rgb=None)
        word = dict(kind="ahem", bounds=[20, 0, 5, 5], rgb=0)
        ink = dict(self.pair, draws=[image, word, word], images=[image], ahem=[word, word],
                   control_images=[image], control_ahem=[word, word], viewport=[800, 600])

        def method(**changes):
            return panel_method(dict(surface=dict(basis=[definition]), basis_controls=[definition],
                                     basis_ink=[dict(ink, **changes)]), True)
        self.assertEqual(method(), "native-panel")
        for key in ("control_images", "images", "draws", "ahem", "control_ahem", "viewport"):
            self.assertEqual(method(**{key: []}), "non-pixel", key)
        self.assertEqual(method(draws=[image, word]), "non-pixel")

    def test_only_observed_zero_height_may_be_blank(self):
        blank = dict(self.pair, rectangles=[], control_rectangles=[], glyph_runs=[],
                     control_glyph_runs=[], images=[], viewport=[0, 0, 784, 1])
        box = [[0, 0, 784, 0], [0, 0, 0, 0]]
        case = dict(surface=dict(generated=[[{}]]), generated_controls=[[{}]], actual=[box], control=[box])

        def method(**changes):
            return panel_method(dict(case, generated_ink=[dict(blank, **changes)]), True)
        self.assertEqual(method(), "native-panel")
        self.assertEqual(method(viewport=[]), "non-pixel")
        box[1][-1] = 10
        self.assertEqual(method(), "non-pixel")
        self.assertEqual(method(rectangles=[1], control_rectangles=[1]), "native-panel")
        case["surface"]["generated"][0][0]["resource"] = {}
        self.assertEqual(method(rectangles=[1], control_rectangles=[1]), "non-pixel")


if __name__ == "__main__":
    unittest.main()
