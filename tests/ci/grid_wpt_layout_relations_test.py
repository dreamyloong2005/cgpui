"""Additional Grid baseline assertions run on native integer offset metrics."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import (cascade, geometry, inline_image, layout_hosts, layout_phases,
                              layout_relations, protocol, wpt_replay)
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
FILES = ["alignment/grid-align-baseline" + mode + ".html" for mode in
         ("", "-vertical", "-vertical-mixed")]
PROGRAM = '''
    setup({explicit_done:true});
    function runTests() {
        var baseline1 = document.getElementById("a");
        var baseline2 = document.getElementById("b");
        checkLayout('.grid', false);
        test(() => {assert_equals(baseline1.offsetLeft + baseline1.offsetWidth / 2,
                 baseline2.offsetLeft, "midpoint")}, "center");
        test(() => {assert_greater_than(baseline1.offsetTop, 0, "top")}, "positive");
        test(() => {assert_less_than(baseline1.offsetTop + baseline1.offsetHeight,
                 4, "edge")}, "bottom");
        done();
    };
    document.fonts.ready.then(()=>{runTests();})
'''


def node(parent, line, tag="div", **attrs):
    return dict(tag=tag, parent=parent, line=line, text="", attrs=attrs)


class LayoutRelationTest(unittest.TestCase):
    def setUp(self):
        self.nodes = [node(-1, 1, **{"class": "grid"}), node(0, 2, id="a"),
                      node(0, 3, id="b", **{"data-expected-width": "5"})]
        self.styles = [dict(display="grid", selected=True, position="relative"), {}, {}]

    def case(self):
        (_, state), = layout_phases.stages([PROGRAM], self.nodes)
        result, = layout_hosts.cases(state, self.styles)
        return result

    def test_offsets_are_rounded_separately_before_arithmetic(self):
        case = self.case()
        self.assertEqual(len(case["checks"]), 4)
        payload = "0 0 10 10 .49 .5 2.49 2 1 0 5 1:" + "0 " * 24
        passed = geometry.compare_bounds(case, payload)
        self.assertEqual(passed["status"], "passed")
        bad = geometry.compare_bounds(case, payload.replace(".49 .5 2.49 2", ".51 .4 2.49 4"))
        self.assertEqual([d["ordinal"] for d in bad["differences"]], [1, 2, 3])
        row, = wpt_replay._rows([{**case, **passed}])
        self.assertEqual(row[2][1], [None, "offset-relation", "assert_equals", [1, 0, 2], [2, 0, 0]])
        broken = deepcopy(case)
        broken["checks"][1]["left"][0] = 3
        self.assertEqual(protocol.request(0, case), protocol.request(0, broken))
        with self.assertRaises(ValueError):
            list(wpt_replay._rows([{**broken, **passed}]))
        with self.assertRaises(ValueError):
            geometry.compare_bounds(broken, payload)

    def test_no_unrecognized_expression_or_ambiguous_target_is_dropped(self):
        for before, after in (("assert_equals", "assert_true"), ("/ 2", "/ 3"),
                              ("baseline1.offsetWidth", "baseline2.offsetWidth"),
                              ("offsetWidth", "offsetHeight"), ("bottom", "center"),
                              ("0, \"top\"", "getValue(), \"top\""),
                              ("done();", "alert('bad'); done();")):
            with self.subTest(after=after), self.assertRaises(ValueError):
                layout_phases.stages([PROGRAM.replace(before, after)], self.nodes)
        self.styles[0].pop("position")
        self.assertEqual(self.case()["kind"], "unsupported")
        for field in ([1, 2, 0], [1, 0, 3], [False, 0, 1], 0, [1, 1], "invalid"):
            with self.assertRaises(ValueError):
                layout_relations.replay(dict(assertion="assert_equals", left=field, right=0), 3)

    def test_real_pinned_testharness_catches_altered_offsets(self):
        browser = cascade.browser_path()
        if not GRID.is_dir() or browser is None:
            self.skipTest("pinned WPT cache and Chromium required")
        cases = geometry.collect(GRID, FILES, browser)
        self.assertEqual([len(cases[f]) for f in FILES], [5, 5, 5])
        checks = [check for f in FILES for c in cases[f] for check in c["checks"]]
        self.assertEqual(len(checks), 112)
        self.assertEqual(sum(check["mode"] == "offset-relation" for check in checks), 16)
        case = self.case()
        payload = "0 0 10 10 .49 .5 2.49 2 1 0 5 1:" + "0 " * 24
        case.update(geometry.compare_bounds(case, payload))
        case["actual"][4] = 3  # corrupt one coordinate after the Python comparison
        case["file"] = "example.html"
        wpt_replay.verify(GRID, {case["file"]: dict(type="geometry")}, [case], browser)
        self.assertEqual(case["status"], "failed")
        self.assertEqual(case["replay_disagreement"], [1])
        self.assertEqual(case["check_layout"], ["passed", "failed", "passed", "passed"])


class InlineImageTest(unittest.TestCase):
    def measure(self, mode="", sideways=False, middle=False, br=False):
        nodes = [node(-1, 1), node(0, 2, "img")]
        nodes[1]["image"] = dict(image_width=2, image_height=1)
        font = {"font-size": "20px", "line-height": "20px", "font-family": "Ahem"}
        if mode:
            font["writing-mode"] = mode
        if sideways:
            font["text-orientation"] = "sideways"
        styles = [font, dict(font, display="inline")]
        styles[1]["width" if mode else "height"] = "50px"
        if middle:
            styles[1]["vertical-align"] = "middle"
        if br:
            nodes.insert(1, node(0, 1, "br"))
            nodes[0]["text"] = "\0"
            styles.insert(1, dict(font, display="inline"))
        return inline_image.content(0, nodes, styles, {0: list(range(1, len(nodes)))})

    def test_image_aspect_ratio_and_line_strut_are_independent_of_grid(self):
        box = self.measure()
        self.assertEqual((box["max_content"], box["line_height"], box["baseline_y"]), (100, 54, 50))
        box = self.measure(middle=True)
        self.assertEqual((box["line_height"], box["baseline_y"]), (50, 33))
        box = self.measure("vertical-rl")
        self.assertEqual((box["max_content"], box["line_height"], box["baseline_x"]), (25, 50, 25))
        box = self.measure("vertical-lr", sideways=True)
        self.assertEqual((box["line_height"], box["baseline_x"]), (54, 4))
        box = self.measure("vertical-rl", br=True)
        self.assertEqual((box["line_height"], box["baseline_x"], box["last_baseline_x"]), (70, 60, 25))
        box = self.measure("vertical-lr", br=True)
        self.assertEqual((box["line_height"], box["baseline_x"], box["last_baseline_x"]), (70, 10, 45))


if __name__ == "__main__":
    unittest.main()
