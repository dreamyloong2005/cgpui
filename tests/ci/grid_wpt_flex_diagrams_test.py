"""The flex WPT host forwards Grid tracks, not reference geometry."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, flex_diagrams, inventory, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
COLUMNS = [f"layout-algorithm/grid-as-flex-item-should-not-shrink-to-fit-00{i}.html"
           for i in range(1, 9)]


def tree(*parents):
    return [dict(tag="div", parent=p, line=i+1, attrs={}, text="") for i, p in enumerate(parents)]


class FlexDiagramTest(unittest.TestCase):
    def setUp(self):
        self.nodes = tree(-1, 0, 1)
        self.styles = [
            {"display": "flex", "flex-direction": "column", "width": "128px",
             "height": "72px", "flex-wrap": "wrap", "align-content": "stretch"},
            {"display": "grid", "align-items": "baseline", "grid-template-rows": "72px"},
            {"height": "100%", "writing-mode": "vertical-lr", "background-color": "rgb(6, 7, 9)"}]

    def diagram(self):
        return flex_diagrams.request(self.nodes, self.styles, 0, False)

    def test_stretch_is_not_a_prescribed_grid_width(self):
        request = self.diagram()
        self.assertEqual(request["property"], "flex-diagram")
        self.assertEqual(request["context"]["width"], 128)
        self.assertTrue(request["context"]["column"])
        item, = request["children"]
        self.assertNotIn("width", item)
        self.assertIn("align-items:baseline", item["template"])
        self.assertIn("grid-template-rows:72px", item["template"])
        leaf, = item["children"]
        self.assertEqual(leaf["height_percent"], 100)
        self.assertIn("writing-mode:vertical-lr", leaf["declarations"])
        wire = protocol.request(0, request)
        request.update(expected_rectangles=[[0, 0, 912, 48, 6, 7, 9]])
        self.assertEqual(protocol.request(0, request), wire)
        self.styles[0]["width"] = "68px"
        self.assertNotEqual(protocol.request(0, self.diagram()), wire)
        self.assertEqual(self.diagram()["children"], request["children"])

    def test_auto_repeat_keeps_preferred_width_and_minimum_separate(self):
        styles = [{"display": "flex", "width": "74px", "height": "61px"},
                  {"width": "20px", "flex-shrink": "0"},
                  {"display": "grid", "grid-template-columns": "repeat(auto-fill, 36px)",
                   "width": "250%"}]
        nodes = tree(-1, 0, 0)
        fixed, grid = flex_diagrams.request(nodes, styles, 0)["children"]
        self.assertFalse(fixed["flex_shrink"])
        self.assertEqual(grid["width_percent"], 250)
        self.assertTrue(grid["probe_auto_min"])
        self.assertNotIn("min_width", grid)
        styles[1].pop("flex-shrink")
        with self.assertRaisesRegex(ValueError, "competing"):
            flex_diagrams.request(nodes, styles, 0)

    def test_fixed_basis_keeps_clip_scrollability_and_probe_separate(self):
        styles = [{"display": "flex", "flex-direction": "column"},
                  {"display": "grid", "flex-basis": "19px"},
                  {"height": "72px"}]
        clip = [styles[0], dict(styles[1], **{"overflow-x": "clip", "overflow-y": "clip"}), styles[2]]
        request = reftest.build(self.nodes, clip, self.nodes, styles, "reference")
        grid, = request["children"]
        self.assertEqual(grid["fixed_basis"], 19)
        self.assertNotIn("height", grid)
        self.assertNotIn("min_height", grid)
        self.assertIs(grid["scrollable_y"], False)
        self.assertNotIn("scrollable_y", request["reference_case"]["children"][0])
        self.assertNotEqual(protocol.request(0, request), protocol.request(0, request["reference_case"]))
        clip[1].update({"overflow-x": "hidden", "overflow-y": "hidden"})
        self.assertIs(flex_diagrams.request(self.nodes, clip, 0)["children"][0]["scrollable_y"], True)
        clip[2]["background-color"] = "rgb(0, 1, 2)"
        with self.assertRaisesRegex(ValueError, "ambiguous fixed flex basis"):
            flex_diagrams.request(self.nodes, clip, 0)

    def test_reject_unmodeled_flex_formatting(self):
        for index, key, value in [(0, "adjust", "none"), (0, "flex-direction", "column-reverse"),
                                  (0, "align-content", "start"), (0, "align-items", "center"),
                                  (0, "justify-content", "space-around"), (1, "flex-basis", "40%"),
                                  (1, "flex-grow", "0.5"), (1, "margin-left", "auto"),
                                  (1, "position", "absolute"), (1, "align-self", "start")]:
            with self.subTest(key=key):
                self.setUp()
                self.styles[index][key] = value
                with self.assertRaises(ValueError):
                    self.diagram()
        self.setUp()
        self.styles.append({"display": "grid"})
        self.nodes = tree(-1, 0, 1, 0)
        with self.assertRaises(ValueError):
            self.diagram()

    @unittest.skipUnless((GRID / COLUMNS[0]).exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_wpt_single_line_stretch_cases(self):
        cases = reftest.collect(GRID, inventory.inventory(GRID, COLUMNS), COLUMNS, cascade.browser_path())
        for name, (case,) in cases.items():
            self.assertEqual(case["property"], "flex-diagram", (name, case))
            self.assertNotIn("width", case["children"][0])
            self.assertIn("expected_rectangles", case)

    @unittest.skipUnless((GRID / "min-size-auto-overflow-clip.html").exists() and cascade.browser_path(),
                         "requires WPT and Chromium")
    def test_wpt_clip_reference_uses_a_separate_flex_host(self):
        test, ref = "min-size-auto-overflow-clip.html", "min-size-auto-overflow-clip-ref.html"
        files = inventory.inventory(GRID, [test, ref])
        request, = reftest.collect(GRID, files, [test], cascade.browser_path())[test]
        self.assertEqual(request["property"], "flex-diagram")
        self.assertEqual(request["reference_case"]["property"], "flex-diagram")
        self.assertEqual(request["reference"], ref)
        self.assertIs(request["children"][0]["scrollable_y"], False)


if __name__ == "__main__":
    unittest.main()
