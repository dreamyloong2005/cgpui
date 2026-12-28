"""Regression tests for isolated, non-browser Flexbox balance adaptations."""
from collections import Counter
from copy import deepcopy
from pathlib import Path
import sys
from types import SimpleNamespace
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import balance, corpus, css_cases, inventory, protocol
from flex_wpt_support.balance_source import mutate


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Balance(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        for name, row in inventory.inventory(folder, names).items():
            if not name.startswith("balance/"):
                continue
            path = folder / name
            checks = balance.collect(path, row)
            if css_cases.handles(path) or row["type"] == "support":
                if checks:
                    raise AssertionError("duplicated support or CSS input: " + name)
                continue
            case, = checks
            cls.cases[path.stem] = case

    def test_reports_every_non_css_source_including_legacy_boxes(self):
        self.assertEqual(len(self.cases), 42)
        totals = Counter(case.get("comparison", case["kind"]) for case in self.cases.values())
        self.assertEqual(totals, {"caption-relative-solid-rgb": 40, "layout-completed": 1,
                                  "checkLayout-offsetWidth": 1})
        case = self.cases["webkit-box-no-balance"]
        box, = case["boxes"]
        self.assertIn("display: -webkit-box", box["style"])
        self.assertIn("flex-wrap: balance", box["style"])
        self.assertIn("-webkit-box-flex: 1", box["children"][0]["style"])
        wrapped = [[[0, 0, 100, 200], [0, 0, 50, 100], [50, 0, 50, 100], [0, 100, 100, 100]]]
        self.assertEqual(balance.compare(case, wrapped)["status"], "failed")

    def test_inline_children_reach_native_as_six_uncombined_atomic_boxes(self):
        for i, width, height in [(1, 100, 50), (2, 50, 100)]:
            case = self.cases[f"balance-available-size-{i:03}"]
            box, = case["boxes"]
            self.assertEqual(len(case["layer"]["colors"]), 10)
            self.assertEqual(len(box["children"]), 3)
            for child in box["children"]:
                self.assertNotIn("width", child)
                self.assertNotIn("height", child)
                self.assertEqual("vertical-rl" in child["style"], i == 2)
                self.assertEqual(child["children"], [dict(inline_block=True, width=width, height=height)] * 2)

    def test_only_authored_dimensions_and_styles_go_to_native(self):
        case = self.cases["balance-001"]
        box, = case["boxes"]
        self.assertNotIn("width", box)  # Reference-only 60px must never reach the test tree.
        self.assertEqual(box["available_width"], 120)
        self.assertIn("flex-wrap: balance;", box["style"])
        self.assertEqual(box["padding_top"], 10)
        self.assertEqual(self.cases["balance-002"]["boxes"][0]["height_percent"], 100)
        self.assertEqual(self.cases["balance-004"]["boxes"][0]["children"][0]["width_percent"], 100)
        self.assertIn("inline-flex", self.cases["balance-line-count-intrinsic-001"]["boxes"][0]["style"])
        minimum = self.cases["balance-line-count-intrinsic-002"]["boxes"][0]
        self.assertTrue(minimum["width_min_content"])
        self.assertNotIn("width", minimum)
        for case in self.cases.values():
            if case["kind"] == "balance":
                altered = deepcopy(case)
                altered["expected"] = "arbitrary reference mutation"
                self.assertEqual(protocol.requests(case), protocol.requests(altered))

    def test_dynamic_sources_retain_initial_state_and_apply_only_the_requested_change(self):
        def phases(i):
            case = self.cases[f"balance-dynamic-{i:03}"]
            old, = case["before"]
            new, = case["boxes"]
            self.assertNotEqual(old, new)
            self.assertEqual(len(case["layer"]["colors"]), len(new["children"]) + 1)
            operation, = protocol.requests(case)
            trees = " ".join(protocol.request(b).removeprefix("layout ") for b in (old, new))
            fills = (c if c is not None else -1 for c in case["layer"]["colors"])
            fields = " ".join(f"{c} 0 0 0" for c in fills)
            self.assertEqual(operation, f"paint observed relayout 1 {trees} {fields}")
            return old, new

        for i, start, end in [(1, 3, 2), (2, None, 2), (3, 3, 1)]:
            old, new = phases(i)
            if start is None:
                self.assertNotIn("flex-line-count", old["style"])
            else:
                self.assertIn(f"flex-line-count: {start};", old["style"])
            self.assertIn(f"flex-line-count: {end};", new["style"])
        for i, wrap in [(4, "balance"), (5, "wrap")]:
            old, new = phases(i)
            self.assertIn(f"flex-wrap: {wrap};", new["style"])
            self.assertEqual(old["children"], new["children"])
        old, new = phases(6)
        self.assertEqual(old["children"][0]["width"], 0)
        self.assertEqual(new["children"][0]["width"], 50)
        old, new = phases(7)
        self.assertEqual(old["children"], new["children"][:-1])
        self.assertEqual(new["children"][-1], {"style": "", "width": 50, "height": 50})

    def test_dynamic_source_rejects_unmodeled_work_or_missing_initial_layout(self):
        node = {"attrs": {"id": "flex"}, "children": [], "style": {}}
        flush = "document.body.offsetTop;\n"
        change = "document.getElementById('flex').style.flexWrap = 'balance';"
        for script in (change, flush + change + " extra();", flush + change + "\n" + change):
            with self.assertRaises(ValueError):
                mutate(SimpleNamespace(roots=[node], scripts=[script]))
        self.assertEqual(node["style"], {})

    def test_rgb_comparison_detects_greedy_layout_and_reference_mutations(self):
        case = self.cases["balance-001"]
        result = [[[0, 0, 120, 80], [10, 10, 25, 25], [45, 10, 25, 25],
                   [10, 45, 25, 25], [45, 45, 25, 25]]]
        self.assertEqual(balance.compare(case, result)["status"], "passed")
        changed = deepcopy(case)
        changed["expected"][-1][2] -= 1
        self.assertEqual(balance.compare(changed, result)["differing_pixels"], 25)
        result[0][-2][0:2] = [80, 10]
        result[0][-1][0:2] = [10, 45]
        self.assertEqual(balance.compare(case, result)["differing_pixels"], 1250)

    def test_complex_reference_accounts_for_transparent_spacers_and_wrap_reverse(self):
        case = self.cases["balance-complex"]
        self.assertEqual(len(case["boxes"][0]["children"]), 26)
        self.assertEqual(len(case["expected"]), 26)
        self.assertEqual(list(Counter(r[1] for r in case["expected"]).values()), [2, 4, 1, 3, 3, 3, 4, 3, 1, 2])
        first, last = self.cases["balance-003"]["expected"][-4::3]
        self.assertEqual(first, [13, 48, 25, 25, 0xffa500])
        self.assertEqual(last, [48, 13, 25, 25, 0x6495ed])

    def test_clipped_overflow_does_not_hide_red_inside_the_box(self):
        case = self.cases["balance-negative-margin-001"]
        result = [[[0, 0, 100, 100], [0, 0, 100, 50], [-50, 50, 200, 50]]]
        self.assertEqual(balance.compare(case, result)["status"], "passed")
        result[0][-1][2] = 149
        self.assertEqual(balance.compare(case, result)["differing_pixels"], 50)

    def test_harness_uses_only_checked_widths_and_crash_probe_needs_all_frames(self):
        case = self.cases["balance-negative-margin-002"]
        self.assertEqual(case["expected"], [[2, 10], [3, 120], [4, 50]])
        self.assertEqual(case["boxes"][0]["children"][1]["margin_right"], -50)
        frames = [[[0, 0, w, 25] for w in (120, 100, 10, 120, 50)]]
        self.assertEqual(balance.compare(case, frames)["status"], "passed")
        frames[0][3][2] -= 1
        self.assertEqual(balance.compare(case, frames)["status"], "failed")
        probe = self.cases["balance-line-break-crash"]
        self.assertEqual([b["children"][0]["min_width"] for b in probe["boxes"]], [50, 100, 150, 100, 50, 150])
        self.assertEqual(balance.compare(probe, [])["status"], "failed")


if __name__ == "__main__":
    unittest.main()
