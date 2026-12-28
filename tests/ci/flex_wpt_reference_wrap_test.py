"""Native flex-flow shorthand, wrapping and no-effect continuous-media breaks."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, protocol, reference, reference_wrap


class WrapBoundaries(unittest.TestCase):
    def test_row_comparisons_have_no_native_or_browser_sizing_dependency(self):
        for name in ("reference_wrap", "reference_wrap_flow"):
            path = Path(reference.__file__).with_name(name + ".py")
            source = path.read_text(encoding="utf8")
            self.assertLess(len(source.splitlines()), 130)
            for token in ("import protocol", "element_flex_", "computed_styles", "getBoundingClientRect"):
                self.assertNotIn(token, source)


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Wrap(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        for name, row in inventory.inventory(folder, names).items():
            if reference_wrap.TARGET.fullmatch(name):
                case, = reference.collect(folder / name, row)
                cls.cases[Path(name).stem.removeprefix("flexbox-")] = case

    def test_complete_input_only_panels(self):
        self.assertEqual(len(self.cases), 15)
        self.assertEqual(sum(len(c["boxes"]) for c in self.cases.values()), 193)
        for case in self.cases.values():
            changed = deepcopy(case)
            changed["expected"] = []
            self.assertEqual(protocol.requests(changed), protocol.requests(case))

    def test_cross_stretch_follows_column_wrapping(self):
        case = self.cases["align-self-stretch-vert-002"]
        self.assertNotIn("width", case["boxes"][0]["children"][0])
        self.assertEqual(case["expected"][0], [[0, 0, 104, 24], [2, 2, 50, 17], [52, 2, 50, 17]])

    def test_page_break_declarations_reach_native_parser_in_screen_context(self):
        for suffix, prop in (("a", "before"), ("b", "after")):
            case = self.cases["break-request-horiz-001" + suffix]
            for i, value in enumerate(("auto", "avoid", "always", "left", "right")):
                self.assertIn(f"page-break-{prop}:{value}", case["boxes"][i]["children"][0]["style"])
                self.assertEqual(case["expected"][i], [[0, 0, 62, 22], [1, 1, 30, 20]])
            nowrap = self.cases["break-request-horiz-002" + suffix]
            self.assertEqual(nowrap["expected"][-1][-1], [41, 1, 20, 20])
            self.assertEqual(case["expected"][-1][-1], [1, 11, 30, 10])

    def test_only_identically_painted_items_are_interchangeable(self):
        for name, expected in [("break-request-vert-001a", "passed"), ("flex-flow-002", "failed")]:
            case = self.cases[name]
            actual = deepcopy(case["expected"])
            actual[-1][1], actual[-1][2] = actual[-1][2], actual[-1][1]
            self.assertEqual(reference.compare(case, actual)["status"], expected)
            actual[-1][1][2] -= 1
            self.assertEqual(reference.compare(case, actual)["status"], "failed")

    def test_hidden_reference_spacer_and_reordered_shorthand(self):
        case = self.cases["flex-flow-002"]
        self.assertIn("flex-flow:wrap column-reverse", case["boxes"][11]["style"])
        self.assertEqual(case["boxes"][11]["children"][0]["text_char_0"], ord("1"))
        self.assertEqual(case["expected"][-1], [[0, 0, 62, 62], [1, 31, 30, 30],
                                                 [31, 31, 30, 30], [1, 1, 30, 30]])

    def test_empty_root_minimum_and_overflow(self):
        case = self.cases["flex-wrap-horiz-002"]
        self.assertEqual(case["boxes"][0]["children"], [])
        self.assertNotIn("width", case["boxes"][0])
        self.assertEqual(case["expected"][0], [[0, 0, 102, 14]])
        self.assertEqual(case["expected"][-1][0], [0, 0, 122, 14])
        vertical = self.cases["flex-wrap-vert-001"]
        self.assertEqual(vertical["expected"][-1][-1], [7, 1, 6, 150])


if __name__ == "__main__":
    unittest.main()
