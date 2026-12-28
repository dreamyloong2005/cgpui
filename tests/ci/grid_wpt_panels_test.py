"""Reftest panels require their own native sizes and complete independent paint."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import cascade, grid_panels, inventory, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
COLOR = "rgb(255, 0, 0)"
BOX = {"width": "50px", "height": "40px", "background-color": COLOR}
ROOT = {"display": "inline-grid", "width": "10px", "height": "15px"}
INK = "0 0 50 40 255 0 0"


def node(parent=-1, **attrs):
    return dict(tag="div", text="", attrs={}, parent=parent, line=1) | attrs


def panels(test, styles, ref, css, wrapper=None, target=None):
    return grid_panels.requests(test, styles, ref, css, "match", True, wrapper, target, reftest.build)


class PanelTest(unittest.TestCase):
    def test_baseline_mismatch_retains_paint_but_always_fails(self):
        case = dict(expected_frame=[50, 40, 22], expected_rectangles=[[0, 0, 50, 40, 255, 0, 0]])
        for color, count in [(INK, 0), (INK.replace("255", "128"), 2000)]:
            result = grid_panels.compare(case, "50 40 25 : " + color, [])
            self.assertEqual(result["status"], "failed")
            self.assertEqual(result["error"], "different panel geometry")
            self.assertEqual(result["differing_pixels"], count)
            self.assertEqual(result["frame"][2], 25)
            self.assertEqual(result["expected_frame"][2], 22)

    def test_differing_paragraphs_are_both_painted_with_the_cascaded_family(self):
        heading = node(tag="p", text="Check the square.", default_family="Example Sans")
        strong = node(0, tag="strong", text="red", default_family="Example Sans")
        other = dict(heading, text="Check the square and no .", offsets=[24])
        p = {"selected": True, "margin-top": "16px", "margin-bottom": "16px"}
        bold = {"selected": True, "display": "inline", "font-weight": "700"}
        plain = dict(BOX, selected=True)
        grid = dict(plain, display="grid")
        wrapper = [{}, {}]

        def pair(emphasis=strong, target=wrapper):
            return grid_panels.requests([heading, node()], [p, grid],
                                        [other, emphasis, node()], [p, bold, plain],
                                        "independent.xht", False, wrapper, target, reftest.build)

        row, = pair()
        self.assertEqual(row["property"], "model-caption")
        match = row["reference_case"]
        for page in (row, match):
            self.assertEqual(page["context"]["default_family"], "Example Sans")
            self.assertEqual(page["context"]["caption_runs"], len(page["children"]) - 1)
            self.assertIn("default_family " + protocol.encode("Example Sans"), protocol.request(0, page))
        self.assertTrue(any(run.get("bold") for run in match["children"]))
        self.assertFalse(any(run.get("bold") for run in row["children"]))
        with self.assertRaises(ValueError):
            pair(dict(strong, default_family="Other"))
        with self.assertRaises(ValueError):
            pair(target=[{}, {"margin-top": "0px"}])
        same, = grid_panels.requests([heading, node()], [p, grid], [heading, node()], [p, plain],
                                      "independent.xht", False, wrapper, wrapper, reftest.build)
        self.assertNotEqual(same.get("property"), "model-caption")

    def test_inline_baseline_whitespace_and_margins_must_match(self):
        nodes = [node(), node(0), node(space_before=True), node(2)]
        root = ROOT | {"margin-bottom": "10px"}
        styles = [root, BOX, root, BOX]
        match = [root | {"grid-template-columns": "50px"}, BOX] * 2
        saved = deepcopy((nodes, styles, match))
        checks = panels(nodes, styles, nodes, match)
        self.assertEqual((nodes, styles, match), saved)
        self.assertEqual(len(checks), 2)
        a, b = checks
        self.assertEqual(b["panel_margins"], [0, 0, 10, 0])
        self.assertTrue(a["compare_baseline"])
        value = f"10 15 9 : {INK}"
        self.assertEqual(reftest.compare(a, value, [("ok", value)])["status"], "passed")
        for bad in ("10 15 10", "10 14 9", "11 15 9", "10 nan 9", "10 15"):
            with self.subTest(bad=bad):
                self.assertEqual(reftest.compare(a, value, [("ok", bad+" : "+INK)])["status"], "failed")
        for ns, css in ((nodes[:2], match[:2]), (nodes, styles), (nodes, match[:-2]),
                        ([*nodes[:2], node(space_before=False), node(2)], match),
                        (nodes, [dict(match[0], **{"margin-bottom": "11px"}), *match[1:]])):
            with self.assertRaises(ValueError):
                panels(nodes, styles, ns, css)

    def test_external_origin_clip_and_independent_paint(self):
        root = {"width": "50px", "height": "40px", "overflow-x": "hidden", "overflow-y": "hidden"}
        inner = {"display": "grid", "margin-left": "-10px", "margin-top": "-30px"}
        check, = panels([node(), node(0), node(1)], [root, inner, dict(BOX, width="60px", height="70px")],
                        [node()], [BOX])
        self.assertEqual(check["context"]["width"], 60)
        self.assertEqual(check["clip"], [50, 40])
        stream = "60 70 70 : 0 0 60 70 255 0 0"
        self.assertEqual(reftest.compare(check, stream)["status"], "passed")
        for bad in ("60 69 255", "59 70 255", "60 70 254", "60 70 256", "60 70 255.1"):
            self.assertEqual(reftest.compare(check, stream.replace("60 70 255", bad))["status"], "failed")
        with self.assertRaises(ValueError):
            panels([node(), node(0), node()], [root, inner, BOX], [node()], [BOX])

    def test_authored_block_overflow_preserves_final_advance(self):
        root = {"display": "grid", "grid-template-rows": "15px"}
        nodes = [node(), node(0), node(), node(2)]
        a, b = panels(nodes, [root, BOX, root, BOX], [node(), node()], [BOX, BOX])
        self.assertNotIn("explicit_height", a)
        self.assertEqual(b["explicit_height"], 15)
        stream = f"784 15 40 : {INK}"
        self.assertEqual(reftest.compare(a, stream)["status"], "failed")
        self.assertEqual(reftest.compare(b, stream)["status"], "passed")
        self.assertEqual(reftest.compare(b, stream.replace("15", "40"))["status"], "failed")

    def test_transparent_block_keeps_inline_size_and_reversed_sideways_axis(self):
        nodes = [node(text=" ", offsets=[1]), node(0), node(1), node(2)]
        style = {"writing-mode": "sideways-lr", "direction": "rtl"}
        leaf = style | {"width": "20px", "height": "40px"}
        item = style | {"max-width": "100%", "background-color": COLOR}
        match = style | {"width": "20px", "background-color": COLOR}
        a, b = [{}, ROOT, item, leaf], [{}, ROOT, match, leaf]
        check, = panels(nodes, a, nodes, b)
        child, = check["children"]
        self.assertEqual((child["min_content"], child["line_height"]), (40, 20))
        self.assertIn("writing-mode:vertical-lr", child["declarations"])
        self.assertIn("max-width:100%", child["declarations"])
        self.assertNotIn("direction:rtl", child["declarations"])
        with self.assertRaises(ValueError):
            panels(nodes, a, [node(text=" ", offsets=[0]), *nodes[1:]], b)
        for change in ({"background-color": COLOR}, {"height": "50%"}, {"direction": "ltr"}):
            with self.assertRaises(ValueError):
                panels(nodes, [*a[:3], leaf | change], nodes, b)

    def test_fractional_paint_is_not_rounded_away(self):
        nodes = [node(), node(0), node(), node(2)]
        a, _ = panels(nodes, [ROOT, BOX]*2, nodes, [ROOT, dict(BOX, height="41px")]*2)
        stream = "10 15 15 : 0 0 1.33333 1 0 200 0"
        self.assertEqual(reftest.compare(a, stream, [("ok", stream)])["status"], "passed")
        for changed in ("1.33334", "1.33332"):
            other = stream.replace("1.33333", changed)
            self.assertEqual(reftest.compare(a, stream, [("ok", other)])["status"], "failed")

    def test_inline_block_reference_keeps_every_break_and_baseline(self):
        br = node(tag="br")
        newline = {"display": "inline", "selected": True}
        group = {"display": "inline-grid", "grid-template-columns": "50px", "grid-template-rows": "40px"}
        child = {"display": "grid", "grid-template-rows": "subgrid", "background-color": COLOR}
        block = dict(BOX, display="inline-block", selected=True)
        test = [node(), node(0), br, node(), node(3)]
        styles = [group, child, newline, group, child]
        ref, css = [node(), br, node()], [block, newline, block]
        a, b = panels(test, styles, ref, css)
        self.assertEqual((a["expected_frame"], b["panel_index"]), ([50, 40, 40], 1))
        self.assertEqual(reftest.compare(b, "50 40 39 : "+INK)["status"], "failed")
        for tree in ([node(), node(), br], [node(), br, node(space_before=True)],
                     [node(), br, node(text="\xa0")], [node(), br, node(image=True)]):
            with self.assertRaises(ValueError):
                panels(test, styles, tree, css)
        with self.assertRaises(ValueError):
            panels(test+[br], styles+[newline], ref+[br], css+[newline])

    def test_first_line_uses_the_authored_scope_not_reference_geometry(self):
        grid = {"display": "grid", "margin-top": "-39px", "grid-template-columns": "30px 20px"}
        item = {"color": "rgba(0, 0, 0, 0)", "background-color": COLOR}
        test = [node(), node(), node(1, text="A"), node(1, text="B")]
        styles = [BOX, grid, item | {"native-first-line": "65px"}, item]
        a, = panels(test, styles, [node()], [BOX])
        b, = panels(test, styles, [node()], [dict(BOX, height="99px")])
        self.assertEqual(protocol.request(0, a), protocol.request(0, b))
        self.assertNotEqual(a["expected_rectangles"], b["expected_rectangles"])
        self.assertEqual(a["context"]["shift_y"], 1)
        self.assertEqual([c.get("first_line") for c in a["children"]], [65, None])
        for change in ({"color": COLOR}, {"line-height": "70px"}, {"width": "30px"}):
            with self.assertRaises(ValueError):
                panels(test, [*styles[:3], item | change], [node()], [BOX])

    @unittest.skipUnless((GRID / "subgrid").exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_pinned_first_lines_and_positioned_grandchild(self):
        names = ["grid-model/grid-item-first-line-001.html", "grid-model/grid-item-first-line-002.html",
                 "relative-grandchild.html"]
        result = reftest.collect(GRID, inventory.inventory(GRID, names), names, cascade.browser_path())
        for i in range(2):
            row, = result[names[i]]
            self.assertEqual([c.get("first_line") for c in row["children"]], [100]+[None]*i)
            self.assertTrue(all(c["paint_first_line"] and c["text_char_0"] == ord("X") for c in row["children"]))
        row, = result[names[2]]
        host, = row["children"]
        self.assertTrue(host["relative_host"])
        self.assertIn("top:-100%", host["children"][0]["declarations"])

    @unittest.skipUnless((GRID / "subgrid").exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_pinned_panels_keep_different_native_requests_and_complete_counts(self):
        inline = {"subgrid/repeat-auto-fill-007.html": 21,
                  "grid-items/grid-item-percentage-sizes-003.html": 49,
                  "grid-definition/grid-auto-repeat-multiple-values-005.html": 41}
        counts = {**inline,
                  "subgrid/subgrid-stretch.html": 16,
                  "grid-items/grid-items-painted-once-001.html": 4,
                  "grid-items/grid-items-painting-order-dom-001.html": 6,
                  "grid-items/grid-intrinsic-maximums.html": 15,
                  "grid-definition/grid-template-columns-fit-content-001.html": 41,
                  "grid-items/aspect-ratio-nonreplaced-max-content-contribution-002.html": 8,
                  "grid-items/grid-item-aspect-ratio-percent-width-001.html": 1,
                  "grid-items/grid-item-minmax-img-002.html": 3,
                  "grid-model/column-property-should-not-apply-on-grid-container-001.html": 2,
                  "subgrid/standalone-axis-size-013.html": 1,
                  "abspos/grid-positioned-items-background-rtl-001.html": 1}
        names = list(counts)
        refs = [row["references"][0] for row in inventory.inventory(GRID, names).values()]
        result = reftest.collect(GRID, inventory.inventory(GRID, names+refs), names, cascade.browser_path())
        for name, count in counts.items():
            rows = result[name]
            self.assertEqual(len(rows), count)
            for i, row in enumerate(rows):
                self.assertEqual(row["kind"], "reftest", name)
                if count > 1 or "panel_index" in row:
                    self.assertEqual(row["panel_index"], i)
                    if name in inline:
                        self.assertTrue(row["compare_baseline"])
                    if "reference_case" in row:
                        self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))
                    else:
                        self.assertTrue(row["expected_rectangles"])
                        self.assertTrue(row["expected_frame"])
                else:
                    self.assertTrue(row["backdrop"])
                    self.assertTrue(row["expected_rectangles"])
        ratio, = result["grid-items/grid-item-aspect-ratio-percent-width-001.html"]
        child, = ratio["children"]
        self.assertIn("aspect-ratio:1 / 1", child["declarations"])
        self.assertEqual(child["width_percent"], 100)
        self.assertNotIn("height", child)
        self.assertIn("glyph_g", child["children"][0])
        for row in result["grid-items/grid-item-minmax-img-002.html"]:
            self.assertTrue(row["compare_baseline"])
            self.assertEqual(row["children"][0]["image_width"], 100)
            self.assertNotIn("image_width", row["reference_case"]["children"][0])
        for row in result["grid-model/column-property-should-not-apply-on-grid-container-001.html"]:
            self.assertIn("column-count:2", row["declarations"])
            self.assertNotIn("column-count", row["reference_case"]["declarations"])


if __name__ == "__main__":
    unittest.main()
