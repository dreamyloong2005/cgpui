"""Ensure reference positions are independent of native Flex test inputs and layout."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, protocol, reference, reference_labels


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Alignments(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows, cls.folder = inventory.inventory(folder, names), folder

        def css(fixtures, _browser):
            fixtures[0]["nodes"][0]["default_family"] = "Example"
            return [[{"padding-left": "16px"}]]

        cls.cases = {}
        with patch.object(reference_labels, "computed_styles", side_effect=css):
            browser = object()
            for name, row in cls.rows.items():
                if any(a.TARGET.fullmatch(name) for a in (reference.reference_self, reference.reference_baseline)):
                    case, = reference.collect(folder / name, row, browser)
                    cls.cases[name.removeprefix("flexbox-")] = case

    def test_control_plans_do_not_reach_the_native_flex_solver(self):
        self.assertEqual(len(self.cases), 41)
        for name, case in self.cases.items():
            changed = deepcopy(case)
            changed["expected"] = []
            self.assertEqual(protocol.requests(case), protocol.requests(changed), name)

    def test_inline_tables_and_raised_spans(self):
        case = self.cases["align-self-baseline-horiz-001b.xhtml"]
        items = case["boxes"][0]["children"]
        self.assertIn("wrap-reverse", case["boxes"][0]["style"])
        self.assertEqual([i["text_shift"] for i in items[2:4]], [1, -1])
        self.assertTrue(items[-1]["italic"])
        self.assertEqual([p["cells"][1]["display"] for p in case["expected"]], ["inline-table", "inline-block"])
        probes = iter([(8, 10, 10), (8, 20, 20)])
        plan = dict(edge=1, available=100, cells=[dict(style={}, lines=i, display="inline-block") for i in (1, 2)])
        out = reference.reference_self.reference_self_offsets.frames(plan, probes)
        self.assertEqual(out[1:], [[1, 11, 10, 10], [11, 1, 20, 20]])

    def test_reverse_baseline_auto_and_negative_margins(self):
        case = self.cases["align-self-baseline-horiz-003.xhtml"]
        first, second, *rest = case["boxes"]
        self.assertIn("flex-wrap:wrap-reverse", first["style"])
        self.assertEqual(second["children"][0]["margin_top"], "auto")
        self.assertEqual(rest[0]["children"][0]["margin_top"], -4)
        self.assertNotIn("inline_offsets", case)
        groups = [[[0, 0, 42, 42], [1, top, 40, 22]] for top in (19, 19, 19, 19, 19, 1, 23, 15, -6)]
        self.assertEqual(reference.compare(case, groups)["status"], "passed")
        groups[-1][1][1] = 1
        self.assertEqual(reference.compare(case, groups)["status"], "failed")

    def test_column_overflow_and_fuzzy_metadata_do_not_clip_intrinsic_width(self):
        case = self.cases["align-self-vert-003.xhtml"]
        root, *probes = case["boxes"]
        self.assertEqual(root["width"], 4)
        self.assertNotIn("available_width", probes[0])
        self.assertEqual(case["pixel_metadata"], [[0, 58], [0, 33]])
        runs = [[[0, 8, 22, 10]] for _ in probes]
        raw = [[[0, 0, 0, 0] for _ in range(1 + len(probes))]]
        goal = reference.compare(case, raw + runs)["control"]
        self.assertEqual(goal[0][1], [1, 1, 22, 10])
        self.assertEqual(goal[0][3], [-17, 21, 22, 10])
        self.assertEqual(goal[0][5], [-8, 41, 22, 10])
        goal[0][1][2] = 4
        self.assertEqual(reference.compare(case, goal + runs)["status"], "failed")

    def test_exported_baselines_and_order_modified_identity(self):
        case = self.cases["baseline-multi-item-vert-001b.html"]
        first, second, *probes = case["boxes"]
        self.assertEqual(first["children"][1]["children"][1]["style"], "order:-1")
        self.assertEqual(second["children"][1]["children"][0]["style"], "order:30")
        runs = [[[0, em * .8, em, em]] for em in (10, 20, 20, 10)]
        a = [[0, 0, 784, 150], [0, 0, 1, 128], [1, 120, 20, 30], [1, 130, 20, 20], [1, 120, 20, 10]]
        b = [[0, 0, 784, 142], [0, 0, 1, 128], [1, 112, 20, 30], [1, 132, 20, 10], [1, 112, 20, 20]]
        self.assertEqual(reference.compare(case, [a, b] + runs)["status"], "passed")
        b[2][1] += 1
        self.assertEqual(reference.compare(case, [a, b] + runs)["status"], "failed")

    def test_invisible_second_line_still_participates_in_layout(self):
        case = self.cases["baseline-multi-line-horiz-001.html"]
        for box, plan in zip(case["boxes"][:3], case["expected"], strict=True):
            host = box["children"][1]
            self.assertIn("flex-wrap:wrap", host["style"])
            self.assertEqual(len(host["children"]), 4)
            self.assertEqual(len(plan["groups"][0][1]), 2)

    def test_empty_box_exports_lower_margin_edge(self):
        case = self.cases["baseline-empty-001a.html"]
        groups = [[[0, 0, 784, 128.2], [0, 0, 1, 128], [x, y, w, h]]
                  for x, y, w, h in [(1, 112, 16, 16), (1, 92, 16, 36), (1, 92, 36, 36),
                                     (1, 106, 22, 22), (1, 108, 16, 20), (3, 106, 16, 20)]]
        self.assertEqual(reference.compare(case, groups)["status"], "passed")
        groups[-1][2][1] += 2
        self.assertEqual(reference.compare(case, groups)["status"], "failed")

    def test_nested_stretch_has_no_injected_inner_width(self):
        case = self.cases["align-self-stretch-vert-001.html"]
        host, probe = case["boxes"]
        self.assertEqual(host["available_width"], 200)
        row = host["children"][0]["children"][0]
        self.assertNotIn("width", row)
        self.assertNotIn("available_width", probe)
        frame = [[0, 0, 200, 15]] * 3 + [[0, 0, 100, 15], [100, 0, 100, 15]]
        self.assertEqual(reference.compare(case, [frame, [[0, 0, 32, 15]]])["status"], "passed")


if __name__ == "__main__":
    unittest.main()
