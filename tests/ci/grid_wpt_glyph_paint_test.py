"""Verify native glyph comparison, including source authentication and paint order."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, diagram, glyph_paint, inventory, protocol, reftest, viewport
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


def pair():
    def request(css):
        return dict(kind="reftest", declarations=css, context={},
                    children=[glyph_paint.label("1", {})])
    return dict(request("display:grid-lanes"), reference_case=request("display:grid"))


STREAM = "0 0 4 4 0 0 255 G 31 1 1 2 2 1 255 0 0 80ff"


class GlyphPaintTest(unittest.TestCase):
    def test_hidden_leaf_keeps_measurement_but_no_ink(self):
        nodes = [dict(tag="div", text=text, attrs={}, parent=parent, line=1)
                 for text, parent in (("", -1), ("1", 0), ("1", 0))]
        style = {"font-size": "24px", "font-family": "monospace", "line-height": "24px",
                 "margin-left": "15px", "padding-top": "20px", "background-color": "rgb(68, 68, 68)"}
        request = diagram.request(nodes, [dict(display="grid"), dict(style, visibility="hidden"), style], 0)
        hidden, visible = request["children"]
        self.assertEqual(hidden, dict(visible, visibility_hidden=True))
        self.assertEqual((hidden["text_em"], hidden["margin_left"], hidden["padding_top"]), (24, 15, 20))
        self.assertEqual((hidden["fill_r"], hidden["text_char_0"]), (68, 49))
        self.assertIn("visibility_hidden 1", protocol.request(0, request))
        c = dict(request, reference_case=pair()["reference_case"] | {"declarations": "display:inline-grid"})
        self.assertEqual(reftest.compare(c, STREAM, [("ok", STREAM)])["status"], "passed")
        for bad in (STREAM + " G 31 1 1 2 2 1 255 0 0 80ff", "0 0 4 4 0 0 255"):
            self.assertEqual(reftest.compare(c, bad, [("ok", STREAM)])["status"], "failed")

    def test_hidden_container_and_unsupported_visibility_stay_rejected(self):
        nodes = [dict(tag="div", text=text, attrs={}, parent=parent, line=1)
                 for text, parent in (("", -1), ("", 0), ("1", 1))]
        root = dict(display="grid")
        with self.assertRaisesRegex(ValueError, "visibility"):
            diagram.request(nodes, [root, dict(root, visibility="hidden"), {}], 0)
        nodes[1]["text"] = "1"
        for style in (dict(visibility="collapse"), dict(visibility="hidden", opacity="0.5")):
            with self.assertRaises(ValueError):
                diagram.request(nodes[:2], [root, style], 0)

    @unittest.skipUnless(GRID.is_dir() and cascade.browser_path(), "requires WPT cache and CSS cascade")
    def test_pinned_gap_reference_retains_all_hidden_sizing_items(self):
        name, ref = "subgrid/grid-gap-001.html", "subgrid/grid-gap-001-ref.html"
        files = inventory.inventory(GRID, [name, ref])
        row, = reftest.collect(GRID, files, [name], cascade.browser_path())[name]
        self.assertEqual(row["kind"], "reftest", row)
        reference = row["reference_case"]
        hidden = [b for b in reference["children"] if b.get("visibility_hidden")]
        self.assertEqual(bytes(b["text_char_0"] for b in hidden), b"EFG")
        self.assertEqual([b["margin_left"] for b in hidden], [15, 10, 15])
        self.assertTrue(all(b["padding_left"] == 20 and b["text_em"] == 24 for b in hidden))
        self.assertEqual(glyph_paint._words(row), glyph_paint._words(reference))
        self.assertEqual(glyph_paint._words(reference)[b"E"], 1)

    def test_positioned_text_preserves_containing_block_and_margins(self):
        nodes = [dict(tag="div", text=text, attrs={}, parent=parent, line=1)
                 for text, parent in (("", -1), ("First item", 0))]
        root = {"display": "grid", "margin-left": "7px", "padding-left": "9px"}
        child = {"position": "absolute", "left": "12px", "grid-column-start": "2"}
        styles = [dict(root, position="relative"), child]
        c = reftest.build(nodes, styles, nodes, [root, {}], "ref", flush=True)
        self.assertEqual(c["context"]["width"], 784)
        self.assertTrue(c["children"][0]["absolute"])
        self.assertEqual(c["children"][0]["left"], 12)
        self.assertEqual(c["children"][0]["text_char_0"], ord("F"))
        self.assertIn("grid-column-start:2", c["children"][0]["declarations"])
        self.assertNotIn("absolute", c["reference_case"]["children"][0])
        with self.assertRaisesRegex(ValueError, "margin"):
            reftest.build(nodes, styles, nodes, [{"display": "grid"}, {}], "ref")
        with self.assertRaisesRegex(ValueError, "external containing block"):
            reftest.build(nodes, [root, child], nodes, [root, {}], "ref")

    def test_exact_half_pixel_boundaries_keep_all_ink(self):
        half = STREAM.replace("4 4", "3.5 4")
        result = reftest.compare(pair(), half, [("ok", half)])
        self.assertEqual(result["status"], "passed")
        self.assertIn("half-pixel", result["comparison"])
        diff = reftest.compare(pair(), STREAM, [("ok", half)])
        self.assertEqual(diff["differing_half_pixel_cells"], 8)
        self.assertEqual(diff["first_difference"]["x"], 3.5)
        ink = reftest.compare(pair(), half, [("ok", half.replace("80ff", "00ff"))])
        self.assertEqual(ink["differing_half_pixel_cells"], 4)
        other = half.replace("3.5", "3.501")
        self.assertEqual(reftest.compare(pair(), other, [("ok", other)])["status"], "unsupported")

    def test_centered_half_pixel_with_fractional_font_height(self):
        # A centered odd-width child and native line metrics can coexist.
        # Check exact horizontal cells and the ordinary 1x vertical coverage.
        stream = STREAM.replace("4 4", "3.5 4.840012")
        refs = [("ok", stream)]
        got = reftest.compare(pair(), stream.replace("4.840012", "4.839996"), refs)
        self.assertEqual(got["status"], "passed", got)
        self.assertIn("horizontal 1/8-pixel", got["comparison"])
        edge = reftest.compare(pair(), stream.replace("3.5", "3.375"), refs)
        self.assertEqual(edge["differing_eighth_pixel_cells"], 5)
        row = reftest.compare(pair(), stream.replace("4.840012", "4.25"), refs)
        self.assertEqual(row["differing_eighth_pixel_cells"], 28)
        ambiguous = stream.replace("4.840012", "4.501")
        self.assertEqual(reftest.compare(pair(), ambiguous, refs)["status"], "unsupported")

    def test_pixel_coverage_and_order(self):
        c = pair()
        same = reftest.compare(c, STREAM, [("ok", STREAM)])
        self.assertEqual(same["status"], "passed")
        self.assertEqual(same["actual"]["glyphs"], 1)
        diff = reftest.compare(c, STREAM, [("ok", STREAM.replace("80ff", "00ff"))])
        self.assertEqual(diff["differing_pixels"], 1)
        self.assertEqual(diff["first_difference"], dict(x=1, y=2, actual=[128, 0, 127], expected=[0, 0, 255]))
        hidden = STREAM + " 0 0 4 4 0 0 255"
        self.assertEqual(reftest.compare(c, hidden, [("ok", STREAM)])["differing_pixels"], 2)

    def test_missing_wrong_and_malformed_glyphs(self):
        for stream in ("", "0 0 4 4 0 0 255", STREAM.replace("31", "32"), STREAM[:-2],
                       STREAM + " G 31", STREAM.replace("80ff", "0000"), STREAM.replace("80ff", "ffzz")):
            with self.subTest(stream=stream):
                self.assertEqual(reftest.compare(pair(), stream, [("ok", STREAM)])["status"], "failed")
        same = pair()
        same["reference_case"] = dict(same)
        self.assertEqual(reftest.compare(same, STREAM, [("ok", STREAM)])["status"], "failed")

    def test_only_source_words_and_style_in_request(self):
        b = glyph_paint.label("  Number \n 1 ", {"font-size": "20px"})
        self.assertEqual(b["text_em"], 20)
        self.assertNotIn("max_content", b)
        self.assertEqual(bytes(b[f"text_char_{i}"] for i in range(8)), b"Number 1")
        c = pair()
        wire = protocol.request(0, c)
        c["reference_case"]["children"].clear()
        self.assertEqual(protocol.request(0, c), wire)
        for style in ({"writing-mode": "vertical-rl"}, {"font-family": "fake"}, {"font-size": "0px"}):
            with self.assertRaises(ValueError):
                glyph_paint.label("1", style)

    def test_canvas_resets_never_hide_geometry(self):
        font = {"font-family": "Ahem", "font-size": "24px", "line-height": "24px",
                "background-color": "rgb(255, 255, 255)"}
        body = font | {"margin-" + k: "0px" for k in ("top", "left", "right", "bottom")}
        self.assertTrue(viewport.origin([dict(wrapper=(font, body))], diagram=True))
        for extra in ({"background-color": "rgb(0, 0, 0)"}, {"padding-left": "1px"}, {"transform": "none"}):
            with self.assertRaises(ValueError):
                viewport.origin([dict(wrapper=(font | extra, body))], diagram=True)
        with self.assertRaises(ValueError):
            viewport.origin([dict(wrapper=(font, body))])
