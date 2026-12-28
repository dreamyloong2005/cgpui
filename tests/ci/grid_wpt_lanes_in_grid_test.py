"""Ordinary Grid roots must run real lanes, not their ordinary Grid matches."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import lanes_in_grid as lanes, protocol, shared_lane_alignment as alignment
from grid_wpt_support import reftest_paint


def tree(*parents):
    return [dict(tag="div", text="", attrs={}, parent=p, line=i+1) for i, p in enumerate(parents)]


ROOT_GRID = {"display": "inline-grid", "grid-template-columns": "20px 40px"}
SHARED = {"display": "grid-lanes", "grid-template-columns": "subgrid", "fit-tolerance": "1px"}
MATCH = {"display": "grid", "grid-template-columns": "subgrid"}
LEAF = {"height": "12px", "background-color": "rgb(255, 0, 0)"}


class LanesInGridTests(unittest.TestCase):
    def test_matrix_preserves_inherited_orientation_and_outlines(self):
        nodes = tree(-1, 0, 1, 2, 3)
        stroke = {"outline-offset": "0px", "outline-style": "solid", "outline-width": "1px",
                  "outline-color": "rgb(1, 2, 3)"}
        axes = {"writing-mode": "sideways-lr", "direction": "rtl"}
        styles = [{"display": "grid"}, {"display": "contents"}, {"display": "grid"} | stroke,
                  MATCH | axes | stroke | {"display": "grid-lanes", "outline-offset": "-1px"},
                  LEAF | axes | {"justify-self": "left"}]
        styles = [s | {"font-size": "0px"} for s in styles]
        match = styles[:3] + [styles[3] | {"display": "grid"}, styles[4] | {"justify-self": "end"}]
        name = "group/alignment/matrix.html"
        row, = lanes.requests(nodes, styles, nodes, match, name, False)
        self.assertEqual(row["property"], "grid-outlines")
        parent, = row["children"]
        child, = parent["children"]
        self.assertEqual(parent["outline_offset"], 0)
        self.assertEqual(child["outline_offset"], -1)
        self.assertIn("direction:ltr", child["template"])
        self.assertIn("writing-mode:vertical-lr", child["template"])
        self.assertIn("justify-self:right", child["children"][0]["declarations"])
        self.assertIn("justify-self:end", row["reference_case"]["children"][0]
                      ["children"][0]["children"][0]["declarations"])
        geom = "1 2 30 30 " * 4
        mark = "1 2 10 10 1 2 3 "
        value = geom + " | " + mark*8
        for bad in (value.replace("1 2 30", "1 3 30", 1), value[:-2]+"4", value[:-len(mark)]):
            result = reftest_paint.compare(row, bad, [("ok", value)])
            self.assertEqual(result["status"], "failed")
        for change in ({"outline-width": "2px"}, {"outline-offset": "-5px"}, {"opacity": "0.2"}):
            with self.assertRaises(ValueError):
                lanes.requests(nodes, styles[:3]+[styles[3] | change, styles[4]], nodes, match, name, False)
        with self.assertRaises(ValueError):
            lanes.requests(nodes, styles, nodes, styles, name, False)
        nodes[4]["text"] = "X"
        with self.assertRaises(ValueError):
            lanes.requests(nodes, styles, nodes, match, name, False)

    def test_root_profile_and_independent_match(self):
        nodes = tree(-1, 0, 1)
        styles = [ROOT_GRID, SHARED, LEAF]
        match = [ROOT_GRID, MATCH, dict(LEAF, height="19px")]
        row, = lanes.requests(nodes, styles, nodes, match, "match.html", False)
        target = row["reference_case"]
        self.assertTrue(row["context"]["ordinary_grid_root"])
        self.assertEqual(row["context"]["grid_profile"], 1)
        self.assertNotIn("grid_profile", target["context"])
        self.assertEqual(row["children"][0]["template"],
                         "display:grid-lanes;grid-template-columns:subgrid;fit-tolerance:1px")
        self.assertEqual(target["children"][0]["template"], "display:grid;grid-template-columns:subgrid")
        self.assertEqual(row["children"][0]["children"][0]["height"], 12)
        self.assertEqual(target["children"][0]["children"][0]["height"], 19)
        self.assertNotEqual(protocol.request(0, row), protocol.request(0, target))
        self.assertIn("fit-tolerance", styles[1])

    def test_unshared_axes_and_panel_context_fail_closed(self):
        nodes = tree(-1, 0, 1)
        for tweak in ({"grid-template-columns": "20px"}, {"grid-template-rows": "subgrid"},
                      {"contain": "size"}, {"position": "absolute"}):
            with self.subTest(tweak=tweak), self.assertRaises(ValueError):
                list(lanes._parts(nodes, [ROOT_GRID, SHARED | tweak, LEAF], False, True))
        for match in ([ROOT_GRID, SHARED, LEAF], [ROOT_GRID | {"margin-top": "1px"}, MATCH, LEAF],
                      [ROOT_GRID | {"vertical-align": "top"}, MATCH, LEAF]):
            with self.assertRaises(ValueError):
                lanes.requests(nodes, [ROOT_GRID, SHARED, LEAF], nodes, match, "match.html", False)

    def test_ratio_changes_preserve_initial_style_and_require_both_targets(self):
        nodes = tree(-1, 0, 1, 0, 3)
        nodes[0]["lane_ratios"] = [1, 2]
        styles = [ROOT_GRID, SHARED, LEAF | {"aspect-ratio": "2"}, SHARED, LEAF | {"aspect-ratio": "1"}]
        (row, _), = lanes._parts(nodes, styles, False, True)
        self.assertTrue(row["context"]["update_ratios"])
        for i, box in enumerate(row["children"]):
            item, = box["children"]
            self.assertEqual(item["updated_ratio"], i+1)
            self.assertEqual(item["declarations"], "aspect-ratio:" + str(2-i))
        with self.assertRaises(ValueError):
            list(lanes._parts(nodes[:-1], styles[:-1], False, True))
        with self.assertRaises(ValueError):
            list(lanes._parts(nodes, [*styles[:3], MATCH, styles[4]], False, True))

    def test_unknown_scripts_rejected_before_parsing(self):
        with tempfile.TemporaryDirectory() as folder:
            for name in lanes.UPDATES:
                path = Path(folder) / name
                path.parent.mkdir(parents=True)
                path.write_text("<script>items[0].style.aspectRatio = '4'</script>", encoding="utf8")
                with self.assertRaisesRegex(ValueError, "unreviewed"):
                    lanes.source(path, Path(folder))

    def test_flex_match_is_a_bounded_strip_not_lane_packing(self):
        nodes = tree(-1, 0, 1, 2, 2)
        styles = [ROOT_GRID | {"grid-template-rows": "40px"}, MATCH, {"display": "flex",
                  "flex-direction": "column", "row-gap": "3px"}, LEAF, {"flex-grow": "1"}]
        self.assertEqual(alignment.strips(nodes, styles)[2]["grid-template-rows"], "12px 1fr")
        for i, change in ((2, {"flex-direction": "row"}), (2, {"flex-wrap": "wrap"}),
                          (1, {"grid-template-columns": "10px"}), (1, {"height": "1px"}),
                          (3, {"height": "41px"}), (3, {"height": "38px"}), (4, {"flex-grow": "2"})):
            bad = styles.copy()
            bad[i] = styles[i] | change
            with self.subTest(change=change), self.assertRaises(ValueError):
                alignment.strips(nodes, bad)
        nodes[-1]["text"] = "visible"
        with self.assertRaises(ValueError):
            alignment.strips(nodes, styles)

    def test_fixed_reference_cannot_lose_style_text_or_margins(self):
        a, b = tree(-1, 0), tree(-1)
        match = LEAF | {"display": "inline-block", "width": "20px"}
        name = "group/alignment/match.html"
        row, = lanes.requests(a, [ROOT_GRID, SHARED], b, [match], name, True)
        self.assertEqual(row["expected_frame"], [20, 12, 12])
        for prop in ({"outline-style": "solid"}, {"width": "0px"}, {"margin-top": "-5px"}):
            with self.assertRaises(ValueError):
                lanes.requests(a, [ROOT_GRID, SHARED], b, [match | prop], name, True)
        with self.assertRaises(ValueError):
            lanes.requests(a, [ROOT_GRID | {"margin-top": "3px"}, SHARED], b, [match], name, True)
        b[0]["text"] = "lost"
        with self.assertRaises(ValueError):
            lanes.requests(a, [ROOT_GRID, SHARED], b, [match], name, True)
