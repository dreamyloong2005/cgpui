"""No native box input may be computed from the positioning controls."""
from collections import Counter
from copy import deepcopy
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, position, protocol
from flex_wpt_support.position_source import mutate


class Boundaries(unittest.TestCase):
    def test_position_leaf_modules_remain_small_and_native_independent(self):
        folder = Path(position.__file__).parent
        for leaf in ("position", "position_controls", "position_floats", "position_pairs", "position_panels",
                     "position_source", "position_style", "position_pixels"):
            source = (folder / (leaf + ".py")).read_text(encoding="utf8")
            self.assertLess(len(source.splitlines()), 130, leaf)
            self.assertNotIn("element_flex_", source)
            self.assertNotIn("import protocol", source)

    def test_dynamic_source_does_not_execute_or_ignore_arbitrary_scripts(self):
        for code in ("child.style.alignSelf='start';", "document.body.offsetTop; child.style.alignSelf='end'; run();"):
            with self.assertRaises(ValueError):
                mutate(SimpleNamespace(scripts=[code]))


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Position(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        for name, row in inventory.inventory(folder, names).items():
            if cases := position.collect(folder / name, row):
                case = cases[0]
                cls.cases[Path(name).stem] = case

    def test_all_position_sources_reach_native_layout(self):
        counts = Counter(case.get("comparison", case["kind"]) for case in self.cases.values())
        self.assertEqual(counts, {"fixed-control-border-boxes": 9, "caption-relative-solid-rgb": 32,
                                  "outer-cb-border-boxes": 3, "positioned-label-strip": 1,
                                  "empty-positioned-viewport": 1, "positioned-scroll-reflow": 1,
                                  "legacy-vertical-label": 1})
        for case in self.cases.values():
            if case["kind"] == "position":
                altered = deepcopy(case)
                altered["expected"] = []
                self.assertEqual(protocol.requests(case), protocol.requests(altered))

    def test_relayout_preserves_first_style_and_compares_the_new_position(self):
        case = self.cases["dynamic-align-self-001"]
        child, = case["before"][0]["children"]
        self.assertTrue(child["flex"])
        self.assertEqual(child["style"], "align-self:end")
        self.assertEqual(case["boxes"][0]["children"][0]["style"], "align-self:start")
        self.assertTrue(protocol.requests(case)[0].startswith("position relayout "))
        frames = [[[0, 0, 200, 200], [0, 0, 100, 100]]]
        self.assertEqual(position.compare(case, frames)["status"], "passed")
        frames[0][1][1] = 100
        self.assertEqual(position.compare(case, frames)["differing_pixels"], 20000)

    def test_asymmetric_borders_and_invalid_output(self):
        case = self.cases["abspos-autopos-htb-rtl"]
        frames = [[[0, 0, 130, 120], [20, 5, 100, 100]]]
        self.assertEqual(position.compare(case, frames)["status"], "passed")
        frames[0][1][0] -= 1
        self.assertEqual(position.compare(case, frames)["differing_pixels"], 200)
        frames[0][1][0] = float("nan")
        for invalid in ([], frames, [frames[0][:1]]):
            self.assertEqual(position.compare(case, invalid)["status"], "failed")

    def test_positioned_reference_is_independent(self):
        case = self.cases["position-absolute-containing-block-002"]
        frames = [[[0, 0, 200, 200], [60, 60, 100, 100]]]
        self.assertEqual(position.compare(case, frames)["status"], "passed")
        changed = deepcopy(case)
        changed["expected"][1][0] += 1
        self.assertEqual(position.compare(changed, frames)["differing_pixels"], 200)

    def test_static_offsets_keep_auto_and_negative_reference_margins(self):
        case = self.cases["flex-abspos-staticpos-margin-002"]
        self.assertEqual(len(case["boxes"]), 20)
        self.assertTrue(any("auto_margin_top" in line for line in protocol.requests(case)))
        self.assertEqual(min(r[0] for r in case["expected"]), -1)

    def test_dotted_borders_use_independent_fixed_control_corners(self):
        case = self.cases["flex-abspos-staticpos-align-self-safe-002"]
        self.assertEqual(len(protocol.requests(case)), 4)
        self.assertIn("safe center", case["boxes"][0]["children"][0]["style"])
        child = case["signature"][0][0]["colors"][1]
        self.assertEqual(child["borders"]["top"], [2, "dotted", 0x800080])
        frames = [[[0, 0, 56, 56], [x, y, 69, 69]] for x, y in [(-21, 8), (8, -21), (-21, -21), (8, 8)]]
        self.assertEqual(position.compare(case, frames)["status"], "passed")
        frames[3][1][0] += 1
        self.assertEqual(position.compare(case, frames)["status"], "failed")

    def test_reverse_and_wrap_controls_have_no_native_reference_requests(self):
        case = self.cases["flow-start-flow-end-reverse-abspos"]
        self.assertEqual(len(protocol.requests(case)), 8)
        self.assertIn("justify-content:flow-start", case["boxes"][0]["style"])
        self.assertEqual(case["expected"][0][1], [61, 1, 20, 20])
        self.assertEqual(case["expected"][4][1], [1, 61, 20, 20])
        tracks = self.cases["flexbox-safe-overflow-position-001"]["expected"]
        self.assertEqual(tracks[0][-1], [151, 18.5, 30, 30])
        self.assertEqual(tracks[1][-1], [61, 33.5, 30, 30])


if __name__ == "__main__":
    unittest.main()
