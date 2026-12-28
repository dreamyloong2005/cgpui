"""Offline safeguards on native checkLayout extraction and CSSOM View checks."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support.corpus import CACHE
from flex_wpt_support.geometry import cases, collect, compare
from flex_wpt_support.geometry_source import FlexFixture
from flex_wpt_support.protocol import requests
from grid_wpt_support.cascade import browser_path


def fixture(markup, script="checkLayout('.test')"):
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "test.html"
        path.write_text(f"<body><script>{script}</script>{markup}</body>", encoding="utf-8")
        return FlexFixture(path, path.parent).snapshots()[-1]


class FlexGeometryTest(unittest.TestCase):
    def test_selected_subtree_and_parent_not_siblings(self):
        markup = """<div data-expected-width="{}">
          <div class="test"><div data-offset-x="20"></div></div>
          <div data-expected-width="500"></div></div>"""
        styles = [{"display": "flex", "position": "relative", "border-left-width": "2px"},
                  {"selected": True}, {}, {}]
        a, = cases("page", fixture(markup.format(100)), styles)
        b, = cases("page", fixture(markup.format(99)), styles)
        self.assertEqual(requests(a), requests(b))
        self.assertEqual(a["counts"], [4])
        self.assertEqual([x["index"] for x in a["expected"]], [0, 2])
        frames = [[[10, 0, 100, 10], [12, 0, 0, 0], [32, 0, 0, 0], [32, 0, 0, 0]]]
        self.assertEqual(compare(a, frames)["status"], "passed")
        self.assertEqual(compare(b, frames)["status"], "failed")

    def test_body_flow_uses_native_sizes_and_margins(self):
        page = fixture("""<div data-expected-height="30"></div>
            <div><div data-offset-x="8" data-offset-y="45"></div></div>""")
        case, = cases("page", page, [
            {"display": "flex", "selected": True, "margin-bottom": "5px"},
            {"display": "flex", "selected": True}, {}])
        frames = [[[0, 0, 20, 30]], [[0, 0, 20, 20], [0, 2, 10, 10]]]
        self.assertEqual(compare(case, frames)["actual"], [30, 8, 45])
        frames[0][0][3] = 29
        self.assertEqual(len(compare(case, frames)["mismatches"]), 2)

    def test_client_integer_rect_fractional_strict_tolerance(self):
        page = fixture("""<div data-expected-client-width="9"
            data-expected-bounding-client-rect-width="9.75"></div>""")
        case, = cases("page", page, [
            {"display": "flex", "selected": True, "border-right-width": "2px"}])
        self.assertEqual(compare(case, [[[0, 0, 10.5, 1]]])["actual"], [9, 10.5])
        self.assertEqual(compare(case, [[[0, 0, 10.75, 1]]])["status"], "failed")
        for malformed in ([], [[]], [[[0, 0, 10, -1]]], [[[0, 0, float("nan"), 1]]]):
            self.assertEqual(compare(case, malformed)["status"], "failed")

    def test_context_distinguishes_indefinite_zero_and_percent_basis(self):
        page = fixture('<div><div data-expected-width="1"></div></div>')

        def root(parent, **style):
            row, = cases("page", page, [parent, {"display": "flex", "selected": True, **style}])
            return row["boxes"][0]

        auto = root({}, width="70px", **{"writing-mode": "vertical-rl"})
        self.assertNotIn("available_height", auto)
        floated = root({"width": "0px"}, float="left")
        self.assertEqual(floated["available_width"], 0)
        self.assertTrue(floated["shrink_to_fit"])
        self.assertEqual(root({"height": "80px"}, height="0px",
                              **{"min-height": "100%"})["available_height"], 80)
        positioned = root({"height": "80px", "position": "relative", "padding-top": "10px"},
                          position="absolute", top="0px", bottom="0px")
        self.assertEqual(positioned["available_height"], 90)

    def test_cannot_skip_dynamic_script_or_unknown_metrics(self):
        with self.assertRaisesRegex(ValueError, "dynamic"):
            fixture("<div></div>", "mutate();checkLayout('div')")
        with self.assertRaisesRegex(ValueError, "unsupported checkLayout"):
            cases("page", fixture('<div data-expected-width="50" data-typo="1"></div>'),
                  [{"display": "flex", "selected": True}])

    def test_pinned_factor_offsets_if_fetched(self):
        root, browser = CACHE / "upstream/css/css-flexbox", browser_path()
        name = "flex-factor-less-than-one.html"
        if not (root / name).is_file() or not browser:
            self.skipTest("requires pinned corpus and CSS cascade browser")
        case, = collect(root, [name], browser)[name]
        self.assertEqual(len(requests(case)), 22)
        self.assertEqual(len(case["expected"]), 42)
        self.assertEqual(sum(x["key"] == "data-offset-x" for x in case["expected"]), 3)


if __name__ == "__main__":
    unittest.main()
