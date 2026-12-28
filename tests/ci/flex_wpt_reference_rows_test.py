"""Compare labeled Flex layouts with independent, fixed non-flex controls."""
from collections import Counter
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, protocol, reference, reference_labels, reference_tiles


class LabelSource(unittest.TestCase):
    def test_only_ua_font_cascade_is_requested_once(self):
        def css(fixtures, _browser):
            doc, = fixtures
            self.assertEqual(doc["css"], "span { padding-left: 1em; }")
            node, = doc["nodes"]
            self.assertEqual(node["text"], "x")
            node["default_family"] = "Example"
            return [[{"padding-left": "17px"}]]

        browser = object()
        with patch.object(reference_labels, "computed_styles", side_effect=css) as cascade:
            self.assertEqual(reference_labels.defaults(browser), ("Example", 17))
            box = reference_labels.label("one", {}, browser)
            self.assertEqual(box["text_family_0"], ord("E"))
            self.assertEqual(box["text_em"], 17)
            cascade.assert_called_once()

    def test_reference_flow_has_no_native_layout_dependency(self):
        folder = Path(reference.__file__).parent
        for name in ("reference_rows_source", "reference_rows", "reference_tiles", "reference_tile_flow"):
            source = (folder / (name + ".py")).read_text(encoding="utf8")
            self.assertLess(len(source.splitlines()), 130)
            for forbidden in ("import protocol", "element_flex_", "getBoundingClientRect", "computed_styles"):
                self.assertNotIn(forbidden, source)


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class LabeledRows(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(folder, names)
        cls.folder = folder
        browser = object()

        def css(fixtures, _browser):
            fixtures[0]["nodes"][0]["default_family"] = "Example"
            return [[{"padding-left": "16px"}]]

        cls.cases = {}
        with patch.object(reference_labels, "computed_styles", side_effect=css):
            for name, row in cls.rows.items():
                # The UA font stub is not a general style cascade for unrelated panels.
                if not name.startswith("flexbox_") and not any(
                        reference_tiles.TARGETS.fullmatch(ref) for ref, _ in row["references"]):
                    continue
                if cases := reference.collect(folder / name, row, browser):
                    case, = cases
                    if case["comparison"] in ("fixed-control-border-boxes", "intrinsic-label-border-boxes"):
                        cls.cases[name] = case

    def test_fixed_reference_dimensions_never_reach_the_native_inputs(self):
        for name, case in self.cases.items():
            changed = deepcopy(case)
            changed["expected"] = []
            self.assertEqual(protocol.requests(case), protocol.requests(changed), name)
        families = Counter(c["comparison"] for name, c in self.cases.items() if name.startswith("flexbox_"))
        self.assertEqual(families, {"fixed-control-border-boxes": 124, "intrinsic-label-border-boxes": 26})
        name = "flexbox_flex-1-1-N.html"
        self.assertFalse(reference.collect(self.folder / name, self.rows[name]))

    def test_em_resolution_preserves_shorthand_invalid_values_and_percentage_basis(self):
        case = self.cases["flexbox_flex-1-1-N-shrink.html"]
        first = case["boxes"][0]["children"][0]
        self.assertEqual(first["style"], "flex:1 1 64px")
        self.assertEqual(first["width"], 80)
        self.assertEqual(first["text_char_0"], ord("o"))
        self.assertEqual(first["margin_top"], 16)
        frames = [[[0, 0, 194, 130], *[[x, 17, 48, 96] for x in (1, 49, 97, 145)]]]
        self.assertEqual(reference.compare(case, frames)["status"], "passed")
        frames[0][1][2] += 1
        self.assertEqual(reference.compare(case, frames)["status"], "failed")
        for name, value in [("N-1-Npercent-shrink", "4 1 50%"), ("0-0-1-unitless-basis", "0 0 4")]:
            child = self.cases[f"flexbox_flex-{name}.html"]["boxes"][0]["children"][0]
            self.assertEqual(child["style"], "flex:" + value)

    def test_mixed_ahem_basis_and_scoped_double_rows(self):
        case = self.cases["flexbox_flex-natural-mixed-basis-auto.html"]
        self.assertEqual([c["word_0"] for c in case["boxes"][0]["children"]], [16, 48, 80, 240])
        self.assertEqual([r[2] for r in case["expected"][0][1:]], [48, 96, 128, 288])
        case = self.cases["flexbox_flex-initial.html"]
        first, second = case["boxes"]
        self.assertEqual(first["children"][0]["style"], "flex:initial")
        self.assertEqual(second["children"][0]["style"], "flex:0 1 auto")
        self.assertEqual(case["expected"][0], case["expected"][1])

    def test_uniformly_colored_numbered_tiles_are_not_interchangeable(self):
        case = self.cases["flex-flow-012.html"]
        self.assertEqual([c["text_char_0"] for c in case["boxes"][0]["children"]], list(map(ord, "4231")))
        frames = [[[0, 0, 100, 100], [50, 50, 50, 50], [50, 0, 50, 50], [0, 50, 50, 50], [0, 0, 50, 50]]]
        self.assertEqual(reference.compare(case, frames)["status"], "passed")
        frames[0][1:3] = reversed(frames[0][1:3])
        self.assertEqual(reference.compare(case, frames)["status"], "failed")
        case = self.cases["flexbox-flex-direction-column.htm"]
        self.assertEqual(case["expected"][0][2], [0, 40, 40, 40])
        self.assertEqual(case["boxes"][0]["children"][1]["line_height"], 40)

    def test_float_reference_reorders_all_writing_mode_strips(self):
        case = self.cases["flexbox-writing-mode-005.html"]
        self.assertEqual(len(case["boxes"]), 8)
        self.assertEqual(case["expected"][0], [[0, 0, 42, 32], [21, 16, 20, 15], [21, 1, 20, 15],
                                                [1, 16, 20, 15], [1, 1, 20, 15]])
        self.assertNotEqual(case["expected"][0], case["expected"][1])

    def test_sideways_lr_matches_independent_fixed_row_tiling(self):
        case = self.cases["flexbox-writing-mode-slr.html"]
        self.assertEqual(len(case["boxes"]), 8)
        self.assertIn("writing-mode:sideways-lr", case["boxes"][0]["style"])
        self.assertEqual(case["expected"][0], [[0, 0, 42, 32], [1, 16, 20, 15], [1, 1, 20, 15],
                                                [21, 16, 20, 15], [21, 1, 20, 15]])
        self.assertNotEqual(case["expected"][0], case["expected"][1])

    def test_independent_intrinsic_controls_have_no_dimensions_or_flex_layout(self):
        case = self.cases["flexbox_flex-0-0-0.html"]
        box, *probes = case["boxes"]
        self.assertEqual(len(probes), 4)
        for probe in probes:
            self.assertTrue(probe["measure_text"])
            self.assertFalse({"width", "height", "style", "children", "flex"} & probe.keys())
        self.assertEqual(box["children"][0]["width"], 80)
        native = [[0, 0, 642, 130], [1, 17, 24, 96], [25, 17, 28, 96], [53, 17, 40, 96], [93, 17, 34, 96]]
        results = [native, *[[[0, 0, w, 19]] for w in (24, 28, 40, 34)]]
        self.assertEqual(reference.compare(case, results)["status"], "passed")
        results[1][0][2] += 1
        self.assertEqual(reference.compare(case, results)["status"], "failed")

    def test_bottom_and_top_anchors_and_fixed_vs_automatic_margins(self):
        case = self.cases["flexbox_align-self-flexend.html"]
        native = [[0, 0, 482, 98], [17, 1, 128, 19], [177, 1, 128, 19], [337, 78, 128, 19]]
        results = [native, *[[[0, 0, 30, 19]] for _ in range(3)]]
        self.assertEqual(reference.compare(case, results)["status"], "passed")
        case = self.cases["flexbox_margin-auto.html"]
        self.assertEqual(case["boxes"][0]["children"][0]["margin_left"], "auto")
        self.assertEqual(case["expected"][0][1][0], 97)


if __name__ == "__main__":
    unittest.main()
