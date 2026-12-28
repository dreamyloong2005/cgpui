"""Label references cannot rely on the test's dimensions, positions or text."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import reference_labels, reftest


def box(parent, text=""):
    return dict(tag="div", text=text, parent=parent, line=1, attrs={})


class LabelReferenceTest(unittest.TestCase):
    def test_fixed_flex_children_have_independent_tracks(self):
        nodes = [box(-1), box(0, "one"), box(0, "two")]
        styles = [{"display": "flex", "width": "70px"}, {"width": "40px"}, {"width": "30px"}]
        actual = [box(-1), box(0, "three")]
        request = reftest.build(actual, [{"display": "grid"}, {"width": "50px"}],
                                nodes, styles, "ref.html")
        target = request["reference_case"]
        self.assertIn("grid-template-columns:40px 30px", target["declarations"])
        self.assertEqual([b["text_char_0"] for b in target["children"]], [111, 116])
        self.assertEqual(styles[0]["display"], "flex")
        for change in ({"width": "69px"}, {"flex-wrap": "wrap"}, {"padding-top": "1px"}):
            with self.subTest(change=change), self.assertRaisesRegex(ValueError, "native paint reference"):
                reftest.build(actual, [{"display": "grid"}, {"width": "50px"}],
                              nodes, [styles[0] | change, *styles[1:]], "ref.html")

    def test_absolute_labels_require_physical_origins(self):
        nodes = [box(-1), box(0, "one")]
        styles = [{"position": "relative", "width": "50px", "height": "90px"},
                  {"position": "absolute", "left": "12px", "top": "23px", "width": "20px", "height": "5px"}]
        out = reference_labels.normalize(nodes, styles, 0, True)
        self.assertEqual(out[0]["display"], "grid")
        self.assertEqual(out[1], styles[1])
        del styles[1]["left"]
        self.assertIs(reference_labels.normalize(nodes, styles, 0, True), styles)

    def test_only_an_inert_single_wrapper_can_surround_the_line(self):
        nodes = [box(-1), box(0), box(1, "a")]
        styles = [{}, {"display": "flex", "flex-direction": "column", "width": "30px"}, {"height": "40px"}]
        out = reference_labels.normalize(nodes, styles, 0, True)
        self.assertEqual(out[1]["grid-template-rows"], "40px")
        nodes[0]["text"] = "loose"
        self.assertIs(reference_labels.normalize(nodes, styles, 0, True), styles)
