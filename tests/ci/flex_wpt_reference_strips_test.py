"""XHTML strip coordinates come from the independent, non-flex references."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, protocol, reference, reference_strips
from flex_wpt_support.reference_strips_source import length


class StripBoundaries(unittest.TestCase):
    def test_limited_reference_length_grammar(self):
        self.assertAlmostEqual(length("calc(5px + 8px / 3)"), 5 + 8 / 3)
        self.assertEqual(length("-22.5px"), -22.5)
        for unsupported in ("calc(4vw / 2)", "calc(8px / x)", "calc(5px + 1em)", "4.2%"):
            with self.assertRaises(ValueError):
                length(unsupported)

    def test_leaf_modules_do_not_use_the_native_layout_or_browser(self):
        for path in Path(reference.__file__).parent.glob("reference_strips*.py"):
            source = path.read_text(encoding="utf8")
            self.assertLess(len(source.splitlines()), 130)
            for token in ("import protocol", "element_flex_", "computed_styles", "getBoundingClientRect"):
                self.assertNotIn(token, source)


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Strips(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        for name, row in inventory.inventory(folder, names).items():
            if not reference_strips.TARGET.fullmatch(name):
                continue
            if cases := reference.collect(folder / name, row):
                case, = cases
                cls.cases[Path(name).stem.removeprefix("flexbox-")] = case

    def test_all_panels_and_only_test_tree_inputs(self):
        self.assertEqual(len(self.cases), 32)
        self.assertEqual(sum(len(c["boxes"]) for c in self.cases.values()), 515)
        for case in self.cases.values():
            changed = deepcopy(case)
            changed["expected"] = []
            self.assertEqual(protocol.requests(changed), protocol.requests(case))

    def test_calculated_fractional_margins_and_collapsed_reference_wrappers(self):
        h = self.cases["justify-content-horiz-002"]
        v = self.cases["justify-content-vert-002"]
        row = h["expected"][17]
        self.assertAlmostEqual(row[1][0], 1 + 8 / 6)
        self.assertEqual(row[2], [30, 3, 54, 16])
        self.assertAlmostEqual(row[3][0], 90 + 8 / 3)
        self.assertEqual(v["expected"][17], [[y, x, height, width] for x, y, width, height in row])
        self.assertEqual(v["boxes"][17]["children"][2]["margin_top"], 3)

    def test_absolute_coordinates_include_every_nested_spacer(self):
        case = self.cases["basic-block-horiz-001"]
        parent = case["boxes"][4]["children"][1]
        self.assertNotIn("width", parent)
        self.assertEqual([child["width"] for child in parent["children"]], [15, 15])
        self.assertTrue(all(child["inline_block"] for child in parent["children"]))
        self.assertEqual(case["expected"][4][-2:], [[171, 1, 15, 15], [186, 1, 15, 15]])
        vertical = self.cases["basic-block-vert-001v"]
        self.assertEqual(vertical["expected"][4][-2:], [[1, 171, 15, 15], [1, 186, 15, 15]])
        self.assertIn("vertical-lr", vertical["boxes"][4]["children"][1]["style"])

    def test_edge_controls_keep_percentages_and_auto_keywords_native(self):
        case = self.cases["mbp-horiz-004"]
        self.assertEqual(case["boxes"][0]["children"][0]["padding_percent_top"], 8)
        self.assertEqual(case["boxes"][0]["children"][2]["margin_percent_top"], 10)
        self.assertEqual(case["expected"][0][2], [5, 17, 10, 10])
        self.assertEqual(case["expected"][2][2], [5, 33, 10, 10])
        self.assertNotIn("height", case["boxes"][0])
        auto = self.cases["margin-auto-horiz-002"]
        self.assertEqual(auto["boxes"][2]["children"][0]["margin_top"], "auto")
        self.assertEqual(auto["expected"][2][3], [42, 17, 20, 20])

    def test_mixed_spacing_controls_use_authored_spacers_and_auto_margins(self):
        wide = self.cases["justify-content-horiz-005"]
        self.assertNotIn("width", wide["boxes"][0])
        self.assertEqual(wide["boxes"][0]["available_width"], 784)
        self.assertEqual(wide["expected"][14][2], [322, 0, 50, 20])
        self.assertEqual(wide["expected"][17][1], [104, 0, 10, 20])
        reverse = self.cases["justify-content-horiz-006"]
        self.assertEqual(reverse["expected"][13][1:], [[190, 0, 10, 20], [0, 0, 50, 20]])
        self.assertEqual(reverse["expected"][14][2], [120, 0, 50, 20])
        self.assertEqual(reverse["expected"][20][1], [180, 0, 10, 20])

    def test_overflow_shift_is_relative_to_a_shared_body_origin(self):
        case = self.cases["justify-content-horiz-003"]
        self.assertEqual(case["expected"][8][1], [-90, 0, 35, 20])
        self.assertEqual(case["expected"][17][1], [0, 0, 35, 20])
        self.assertEqual(case["boxes"][8]["width"], 30)
        self.assertEqual(case["boxes"][8]["children"][0]["style"], "flex:0 0 35px")

    def test_disagreement_in_the_pinned_right_control_is_not_normalized_away(self):
        case = self.cases["justify-content-horiz-004"]
        right = case["expected"][-3:]
        end = case["expected"][6:9]
        self.assertEqual([group[1][0] for group in right], [0, 0, -100])
        self.assertEqual([group[1][0] for group in end], [-15, -67, -122])
        actual = deepcopy(case["expected"])
        actual[-3:] = deepcopy(end)
        for root, *_ in actual:
            root[2] = 30
        verdict = reference.compare(case, actual)
        self.assertEqual(verdict["status"], "failed")
        self.assertEqual(verdict["max_difference"], 67)
        viewport = verdict["viewport"]
        self.assertEqual(viewport["size"], [800, 600])
        self.assertEqual(viewport["visible_box_differences"], [])
        self.assertEqual(viewport["first_difference_y"], 600)
        self.assertEqual(viewport["different_panels"], [25, 26, 27])
        actual[-3][1][1] -= 1
        self.assertEqual(reference.compare(case, actual)["viewport"]["visible_box_differences"], [[25, 1]])
        actual[-3][1][1] = 0
        actual[0][0][3] -= 1
        self.assertTrue(reference.compare(case, actual)["viewport"]["visible_box_differences"])
        actual[0][0][3] += 1
        actual[2][1][0] += 1
        self.assertEqual(reference.compare(case, actual)["viewport"]["visible_box_differences"], [[3, 1]])

    def test_control_checks_every_panel_and_reorders_by_paint(self):
        case = self.cases["mbp-horiz-003-reverse"]
        self.assertEqual(case["expected"][2], [[0, 0, 240, 50], [145, 14, 80, 20], [25, 14, 120, 20]])
        actual = deepcopy(case["expected"])
        self.assertEqual(reference.compare(case, actual)["status"], "passed")
        actual[-1][-1][0] += 1
        self.assertEqual(reference.compare(case, actual)["status"], "failed")
        with self.assertRaises(ValueError):
            reference.compare(case, actual[:-1])

    def test_auto_margins_and_writing_mode_are_retained_as_authored(self):
        case = self.cases["margin-auto-horiz-001"]
        self.assertEqual(case["boxes"][0]["children"][0]["margin_left"], "auto")
        self.assertEqual(case["expected"][0][1], [180, 0, 20, 20])
        case = self.cases["justify-content-wmvert-001"]
        self.assertIn("writing-mode:vertical-lr", case["boxes"][0]["style"])
        self.assertEqual(case["expected"][2][1], [0, 190, 20, 10])


if __name__ == "__main__":
    unittest.main()
