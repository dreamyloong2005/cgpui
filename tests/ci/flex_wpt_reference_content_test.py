"""Behavioral checks for content basis, auto minima and native overflow clips."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference, reference_labels


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class AdditionalReferences(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)

        def css(fixtures, _browser):
            fixtures[0]["nodes"][0]["default_family"] = "Example"
            return [[{"padding-left": "16px"}]]

        cls.cases = {}
        with patch.object(reference_labels, "computed_styles", side_effect=css):
            browser = object()
            for name, row in rows.items():
                if any(a.TARGET.fullmatch(name) for a in (reference.reference_overflow,
                       reference.reference_min, reference.reference_content)):
                    cls.cases[name.removeprefix("flexbox-")], = reference.collect(folder / name, row, browser)

    def test_native_requests_do_not_serialize_reference_rectangles(self):
        self.assertEqual(len(self.cases), 25)
        for name, case in self.cases.items():
            changed = deepcopy(case)
            changed.update(expected=[], name="other", reference="other")
            self.assertEqual(protocol.requests(case), protocol.requests(changed), name)

    def test_clipping_is_decided_by_the_native_command_not_the_python_style(self):
        case = self.cases["overflow-horiz-003.html"]
        self.assertTrue(all(q.startswith("paint ") for q in protocol.requests(case)))
        self.assertEqual(case["boxes"][1]["children"][0]["height"], 200)
        self.assertEqual(case["expected"][4][3], 70)
        raw = "70 70 3 0 0 70 70 8388736 0 7.5 0 20 200 255 {} 42.5 0 20 20 32896 0"
        visible = ("ok", raw.format("0"))
        clipped = ("ok", raw.format("1 0 0 70 70"))
        self.assertEqual(evaluate.compare(case, [visible, clipped])["status"], "passed")
        self.assertEqual(evaluate.compare(case, [visible, visible])["status"], "failed")

    def test_content_does_not_replace_authored_main_size_with_the_control(self):
        case = self.cases["flex-basis-content-001a.html"]
        first, second, third = case["boxes"]
        self.assertNotIn("width", first["children"][0])
        self.assertEqual(second["children"][0]["width"], 0)
        self.assertIn("flex-basis:content", second["children"][0]["style"])
        self.assertEqual(third["children"][0]["height"], 0)
        self.assertEqual(case["expected"][0], case["expected"][1])
        self.assertAlmostEqual(case["expected"][0][-1][2], 4 + 46 * 20 / 150)
        self.assertAlmostEqual(case["expected"][2][-1][2], 4 + 8 * 20 / 150)
        self.assertEqual(self.cases["flex-basis-content-002b.html"]["expected"][2][1][3], 24)

    def test_floated_inline_and_nested_controls_count_each_edge_once(self):
        case = self.cases["flex-basis-content-003b.html"]
        frames = deepcopy(case["expected"])
        self.assertEqual(frames[2][1], [0, 0, 55, 16])
        self.assertEqual(frames[2][4], [36, 2, 17, 12])
        self.assertEqual(reference.compare(case, frames)["status"], "passed")
        frames[2][4][2] -= 2
        self.assertEqual(reference.compare(case, frames)["status"], "failed")

    def test_automatic_minimum_uses_content_or_specified_size_not_flex_basis(self):
        case = self.cases["min-width-auto-001.html"]
        self.assertEqual(case["boxes"][2]["children"][0]["width"], 50.1)
        self.assertEqual(case["expected"][2][1][2], 54)
        self.assertIn("flex-basis:10px", case["boxes"][-1]["children"][0]["style"])
        self.assertEqual(case["expected"][-1][1][2], 84)
        for name in ("min-width-auto-003.html", "min-width-auto-004.html"):
            case = self.cases[name]
            self.assertEqual([b["children"][0]["scrollable_x"] for b in case["boxes"]], [False, True, True, True])
            self.assertEqual([r[1][2] for r in case["expected"]], [84, 30, 30, 30])

    def test_stretched_images_retain_source_dimensions(self):
        case = self.cases["min-width-auto-006.html"]
        self.assertEqual([b["children"][0]["children"][0]["image_width"] for b in case["boxes"]], [20, 60])
        self.assertEqual([r[2] for r in case["expected"]], [[1, 1, 100, 100]] * 2)

    def test_indefinite_percentage_height_uses_a_standalone_run(self):
        case = self.cases["flex-direction-column-percentage-ignored.html"]
        self.assertEqual(case["boxes"][0]["children"][0]["height_percent"], 1)
        self.assertNotIn("height_percent", case["boxes"][1])
        frames = [[[0, 0, 784, 10], [0, 0, 784, 17]], [[0, 0, 242, 17]]]
        self.assertEqual(reference.compare(case, frames)["status"], "passed")
        frames[0][1][3] = .1
        self.assertEqual(reference.compare(case, frames)["status"], "failed")


if __name__ == "__main__":
    unittest.main()
