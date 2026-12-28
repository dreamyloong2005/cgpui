"""Dynamic checkLayout is a sequence of inert trees, not a JS execution host."""
from copy import deepcopy
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, geometry, layout_hosts, protocol
from grid_wpt_support.corpus import CACHE
from grid_wpt_support.fixtures import Fixture

GRID = CACHE / "upstream/css/css-grid"
DOM = '<div id="grid" class="grid"><div id="item" style="width:5px!important"></div></div>'
STEPS = '''item.setAttribute("data-offset-x", "2");
           checkLayout('#grid', false);
           item.style.width = "13px";
           item.setAttribute("data-offset-x", "6");
           checkLayout('#item', true);'''


class LayoutPhasesTest(unittest.TestCase):
    def fixture(self, script=STEPS, dom=DOM):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "a.html"
            path.write_text(dom + "<script>setup({explicit_done:true});"
                            "document.fonts.ready.then(()=>{" + script + "});</script>", encoding="utf8")
            return Fixture(path, path.parent)

    def test_independent_selector_expectations_and_inline_declarations(self):
        fixture = self.fixture()
        before = deepcopy(fixture.nodes)
        (one, first), (two, second) = fixture.stages()
        self.assertEqual((one, two), ("#grid", "#item"))
        self.assertEqual(first[1]["attrs"]["data-offset-x"], "2")
        self.assertEqual(second[1]["attrs"]["data-offset-x"], "6")
        self.assertNotIn("style_changes", first[1])
        self.assertEqual(second[1]["attrs"]["style"], "width:5px!important")
        self.assertEqual(second[1]["style_changes"], [("width", "13px")])
        second[1]["attrs"].clear()
        self.assertEqual(first[1]["attrs"]["id"], "item")
        self.assertEqual(fixture.nodes, before)
        self.assertNotIn("setAttribute(\"data-offset", cascade.page([{"nodes": second}]))

    def test_no_partial_phases_or_hidden_assertions(self):
        scripts = [STEPS + "assert_equals(1, 2);", STEPS + "anotherHelper();",
                   STEPS.replace("false", "true"), STEPS.replace("true", "false"),
                   STEPS.replace("true", "flag"), STEPS.replace("'#grid'", "getSelector()"),
                   STEPS.replace("width", "position"), STEPS.replace("item.", "other."),
                   STEPS.replace("data-offset-x", "data-unknown"),
                   STEPS.replace('"13px"', "getSize()"), "if(false){" + STEPS + "}",
                   STEPS.replace('"6"', '"nan"'), "// " + STEPS.replace("\n", " ")]
        for script in scripts:
            with self.subTest(script=script), self.assertRaises(ValueError):
                self.fixture(script).stages()
        with self.assertRaises(ValueError):
            self.fixture(dom=DOM + '<div id="item"></div>').stages()

    def test_phase_identity_in_native_requests(self):
        def computed(inputs, browser):
            self.assertEqual([r["selector"] for r in inputs], ["#grid", "#item"])
            return [[dict(display="grid", position="relative", selected=i == 0),
                     dict(width=f"{width}px", selected=i == 1)] for i, width in enumerate([5, 13])]
        with patch.object(geometry, "Fixture", return_value=self.fixture()), \
                patch.object(cascade, "computed_styles", side_effect=computed):
            cases = geometry.collect(Path("."), ["grid.html"], object())["grid.html"]
        self.assertEqual([c["layout_phase"] for c in cases], [1, 2])
        self.assertEqual([c["checks"][0]["value"] for c in cases], [2, 6])
        self.assertEqual([c["children"][0]["width"] for c in cases], [5, 13])

    def test_extra_resolved_assertion_cannot_be_discarded(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "test.html"
            path.write_text("""<body onload="checkLayout('.grid')">
                <div class=grid id=g data-expected-width=11></div>
                <script>test(()=>{assert_equals(getComputedStyle(document.getElementById('g'))
                    .gridTemplateColumns,'11px');},'resolved columns');</script>""", encoding="utf8")
            (_, nodes), = Fixture(path, path.parent).stages()
        box, resolved = list(layout_hosts.cases(nodes, [dict(display="grid", selected=True, width="11px")]))
        self.assertEqual((box["kind"], resolved["kind"]), ("geometry", "resolved"))
        self.assertEqual(resolved["expected"], ["11px"])
        self.assertEqual(resolved["property"], "grid-template-columns")
        self.assertEqual(resolved["context"], box["context"])
        invalid, = list(layout_hosts.cases(nodes, [dict(display="grid", selected=False)]))[-1:]
        self.assertEqual(invalid["kind"], "unsupported")

    def test_max_content_wrapper_uses_native_basis_not_expected_width(self):
        nodes = self.fixture().nodes
        nodes[0].update(style_changes=[("height", "400px")])
        nodes[0]["attrs"]["data-expected-width"] = "50"
        styles = [dict(width="max-content", height="400px", selected=True),
                  {"display": "grid", "min-height": "100%", "grid-auto-columns": "50px"}]
        first, = layout_hosts.cases(nodes, styles)
        self.assertEqual(first["context"]["min_height"], 400)
        self.assertNotIn("width", first["context"])
        nodes[0]["attrs"]["data-expected-width"] = "900"
        second, = layout_hosts.cases(nodes, styles)
        self.assertEqual(protocol.request(0, first), protocol.request(0, second))
        self.assertEqual(second["checks"][0]["value"], 900)
        styles[1]["padding-top"] = "1px"
        invalid, = layout_hosts.cases(nodes, styles)
        self.assertEqual(invalid["kind"], "unsupported")


@unittest.skipUnless(GRID.is_dir(), "pinned WPT cache not populated")
class PinnedStagesTest(unittest.TestCase):
    def stages(self, file):
        return Fixture(GRID / file, GRID).stages()

    def test_auto_margins_and_intrinsic_baseline_matrix(self):
        files = list(GRID.glob("alignment/grid-*-axis-alignment-auto-margins-00[1-7].html"))
        self.assertEqual(len(files), 14)
        for path in files:
            before, after = self.stages(path)
            self.assertEqual(before[0], after[0])
            self.assertFalse(any("style_changes" in n for n in before[1]))
            self.assertEqual(sum("style_changes" in n for n in after[1]), 1)
        for i, count in enumerate([48, 48, 24, 24, 24, 24], 1):
            stages = self.stages(f"layout-algorithm/baseline-alignment-affects-intrinsic-size-{i:03}.html")
            self.assertEqual(len({selector for selector, _ in stages}), count)
            self.assertEqual(stages[0][0], "#grid1-auto-auto")
            self.assertTrue(stages[-1][0].endswith("-0px-max-content"))

    def test_child_insert_remove_order_and_named_lines(self):
        for name, first, last, count in (("addition", 13, 29, 20), ("removal", 29, 13, 20)):
            stages = self.stages(f"placement/grid-auto-placement-item-{name}-001.html")
            self.assertEqual((len(stages), len(stages[0][1]), len(stages[-1][1])), (count, first, last))
            for _, nodes in stages:
                for i, n in enumerate(nodes):
                    self.assertLess(n["parent"], i)
        for name, count in (("addition", 63), ("removal", 66)):
            stages = self.stages(f"layout-algorithm/grid-track-sizing-item-{name}-001.html")
            self.assertEqual(len(stages), count)
        stages = self.stages("placement/grid-placement-dynamic-change-001.html")
        self.assertEqual(len(stages), 88)
        self.assertNotIn("differentNamedGridLines", stages[0][1][1]["attrs"]["class"])
        self.assertIn("differentNamedGridLines", stages[-1][1][1]["attrs"]["class"])
        stages = self.stages("placement/grid-auto-placement-order-change-001.html")
        self.assertEqual(len(stages), 4)
        third, = [n for n in stages[-1][1] if n["attrs"].get("id") == "thirdGridItem"]
        self.assertEqual(third["style_changes"][-1], ("order", "10"))

    def test_track_tables_and_changed_or_untrusted_helper_bodies(self):
        files = {"grid-change-auto-repeat-tracks.html": 8, "grid-change-fit-content-argument-001.html": 4,
                 "grid-change-intrinsic-size-with-auto-repeat-tracks-001.html": 8,
                 "grid-template-columns-rows-changes-001.html": 21}
        for file, count in files.items():
            f = Fixture(GRID / "grid-definition" / file, GRID)
            self.assertEqual(len(f.stages()), count)
            f.scripts = [s.replace("data-expected-width", "data-expected-height") for s in f.scripts]
            with self.assertRaises(ValueError):
                f.stages()
        f = Fixture(GRID / "layout-algorithm/grid-track-sizing-item-addition-001.html", GRID)
        f.scripts = [s.replace("XXXX XXXX XXXX", "<p>XX</p>") for s in f.scripts]
        with self.assertRaises(ValueError):
            f.stages()


if __name__ == "__main__":
    unittest.main()
