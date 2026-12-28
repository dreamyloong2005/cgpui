"""Verify the original scroll targets, native-only inputs, and CSSOM comparisons."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import evaluate
from flex_wpt_support.corpus import CACHE
from flex_wpt_support.geometry import cases, collect
from flex_wpt_support.protocol import requests
from grid_wpt_support.cascade import browser_path


class ScrollGeometry(unittest.TestCase):
    def test_scroll_dimensions_are_never_passed_to_layout(self):
        def row(value):
            attrs = {"data-expected-scroll-height": str(value)}
            source = dict(nodes=[dict(tag="div", attrs=attrs, text="", line=1, parent=-1)], selector="div")
            style = dict(display="flex", width="80px", height="30px", selected=True)
            return cases("scroll", source, [style])[0]

        a, b = row(60), row(90)
        self.assertEqual(requests(a), requests(b))
        self.assertTrue(requests(a)[0].startswith("scroll 0 "))
        response = [("ok", "80 30 80 59.5 80 30")]
        self.assertEqual(evaluate.compare(a, response)["status"], "passed")
        self.assertEqual(evaluate.compare(b, response)["status"], "failed")
        for bad in ("80 30 80 60 80", "80 30 80 nan 80 30", "-3 30 80 60 80 30"):
            with self.assertRaisesRegex(ValueError, "invalid native scroll metrics"):
                evaluate.compare(a, [("ok", bad)])

    def test_native_gutter_is_measured_independently(self):
        case = dict(kind="scroll", box={}, indices=[1], probe={},
                    expected=[dict(target=0, operation="offset", axis=0, value=70, gutter=True)])
        self.assertEqual(len(requests(case)), 2)
        for width, state in [(90, "passed"), (100, "failed")]:
            result = evaluate.compare(case, [("ok", "78 40 78 70 80 42"),
                                             ("ok", f"{width} 100 100 100 100 100")])
            self.assertEqual(result["status"], state)

    def test_pinned_scroll_matrix_if_fetched(self):
        root, browser = CACHE / "upstream/css/css-flexbox", browser_path()
        if not root.is_dir() or not browser:
            self.skipTest("requires pinned corpus and CSS cascade browser")
        sizes = {"negative-overflow": 11, "negative-overflow-002": 72, "negative-overflow-003": 48,
                 "negative-overflow-004-no-padding": 96, "select-as-flex-item-child-with-overflow": 1,
                 "select-as-flex-item-with-overflow": 1, "overflow-auto-008": 1,
                 "flexbox-min-height-auto-003": 4, "flexbox-min-height-auto-004": 4, "overflow-auto-006": 10}
        rows = collect(root, [k + ".html" for k in sizes], browser)
        for name, size in sizes.items():
            cases_ = rows[name + ".html"]
            self.assertEqual(cases_[0]["kind"], "scroll", cases_[0].get("reason"))
            self.assertEqual(len(cases_), size, name)
        self.assertEqual(rows["overflow-auto-008.html"][0]["indices"], [0, 1])
        for suffix, count in [("003", 10), ("004", 11)]:
            self.assertEqual(sum(len(row["expected"]) for row in rows[f"flexbox-min-height-auto-{suffix}.html"]), count)


if __name__ == "__main__":
    unittest.main()
