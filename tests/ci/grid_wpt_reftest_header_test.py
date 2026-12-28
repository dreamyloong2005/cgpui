"""Paired captions may shift both diagrams, never become their reference."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import reference, reftest, viewport


class ReftestHeaderTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.grid = Path(tmp.name)
        self.style = {"font-size": "15px", "font-family": "monospace", "line-height": "15px",
                      "margin-top": "15px", "margin-bottom": "15px"}

    def source(self, css="", text="Check the blue boxes."):
        path = self.grid / "diagram.html"
        path.write_text(f"<style>{css}</style><p>{text}</p><div></div>", encoding="utf-8")
        return reftest.source(path, self.grid)

    def test_prose_and_computed_style_must_both_match(self):
        def pair(label="Check the blue boxes.", extra=None):
            nodes = self.source()["nodes"]
            ref = self.source(text=label)["nodes"]
            actual = [self.style, {"display": "grid", "width": "20px", "height": "30px"}]
            target = [{**self.style, **(extra or {})}, {"width": "20px", "height": "30px",
                                                        "background-color": "rgb(0, 0, 255)"}]
            return reftest.build(nodes, actual, ref, target, "ref")

        self.assertEqual(pair()["kind"], "reftest")
        with self.assertRaisesRegex(ValueError, "different explanatory"):
            pair("Check the red boxes.")
        with self.assertRaisesRegex(ValueError, "different explanatory"):
            pair(extra={"font-size": "16px", "line-height": "16px"})
        with self.assertRaisesRegex(ValueError, "different explanatory"):
            pair(extra={"margin-bottom": "12px"})

    def test_cannot_drop_layout_or_paint(self):
        nodes = self.source()["nodes"]
        for extra in ({"float": "left"}, {"position": "absolute"}, {"margin-top": "-12px"},
                      {"background-color": "rgb(200, 30, 20)"}, {"display": "flex"},
                      {"overflow-x": "hidden"}, {"::after": {"content": '"test"'}},
                      {"height": "10px"}, {"font-family": "Ahem"}, {"line-height": "normal"}):
            with self.subTest(extra=extra), self.assertRaises(ValueError):
                reftest.caption(nodes, [{**self.style, **extra}, {}])

    def test_canvas_reset_checked_on_both_elements(self):
        css = "body,html { color:black; background:white; font:15px/1 monospace; margin:0; }"
        result = self.source(css)
        self.assertTrue(result["check_wrapper"])
        self.assertEqual(result["css"], css)
        margins = {"margin-" + k: "0px" for k in ("top", "bottom", "left", "right")}
        self.assertTrue(viewport.origin([dict(wrapper=[{}, margins])], diagram=True))
        for doc, body in (({"padding-top": "12px"}, {}), ({}, {"transform": "scale(2)"})):
            with self.assertRaises(ValueError):
                viewport.origin([dict(wrapper=[doc, body])], diagram=True)

    def test_no_arbitrary_import_or_conditionals(self):
        css = self.source('@import "/fonts/ahem.css"; :root {font:30px/1 Ahem;}')["css"]
        self.assertIn(":root {font:30px/1 Ahem;}", css)
        self.assertNotIn("@import", css)
        for css in ('@import "/fonts/ahem.css" print;', '@import "/other.css";',
                    '@import "support/grid-lanes-intrinsic-sizing-visual.css";',
                    '@import "/fonts/ahem.css"; @import "/other.css";',
                    '@media screen {p {height: 4px}}', '@container (min-height:1px) {}',
                    '/* comment */ :root {overflow:scroll}', 'html{display:grid}',
                    '@supports (display:grid) { body {display:none} }',
                    ':root { font:30px/1 Ahem; print-color-adjust:exact; }'):
            with self.subTest(css=css), self.assertRaises(ValueError):
                self.source(css)

    def test_style_media_attribute_is_not_unconditional(self):
        path = self.grid / "print.html"
        path.write_text('<style media="print">p{display:none}</style><div></div>', encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "conditional stylesheet"):
            reftest.source(path, self.grid)

    def test_only_static_screen_width_grid_queries_reach_cascade_intact(self):
        rule = '.box{grid-template-columns:2fr 1fr;grid-template-areas:"name value";}'
        query = '@media screen and (min-width: 425px)'
        css = query + "{" + rule + "}"
        self.assertEqual(self.source(css)["css"], css)
        for bad in (css.replace("screen", "print"), css.replace("min-width", "height"),
                    css.replace("425px", "50em"), css.replace("columns", "rows"),
                    css.replace(".box", "body"), css.replace(rule, "p{height:1px}"),
                    css.replace(rule, rule+"@supports(display:grid){}")):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                self.source(bad)

    def test_percentage_float_reference_uses_own_document_box_only(self):
        nodes = [dict(tag="div", parent=-1, text="") for _ in range(2)]
        fill = {"min-height": "48px", "float": "left", "background-color": "rgb(7, 8, 9)"}
        styles = [fill | {"width": width} for width in ("75%", "25%")]
        for flush, x in ((False, 588), (True, 600)):
            first, second = reference.rectangles(nodes, styles, flush=flush)
            self.assertEqual(first, [0, 0, x, 48, 7, 8, 9])
            self.assertEqual(second, [x, 0, x/3, 48, 7, 8, 9])
        for change in ({"width": "50%"}, {"float": "right"}, {"clear": "left"},
                       {"height": "100px"}, {"width": "12%"}, {"position": "relative"}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                reference.rectangles(nodes, [styles[0], styles[1] | change])

    def test_implied_caption_end_and_eof_keep_all_children(self):
        path = self.grid / "diagram.html"
        path.write_text("<p>Example <strong>caption</strong><div><div></div><div></div>",
                        encoding="utf-8")
        nodes = reftest.source(path, self.grid)["nodes"]
        self.assertEqual([(n["tag"], n["parent"]) for n in nodes],
                         [("p", -1), ("strong", 0), ("div", -1), ("div", 2), ("div", 2)])
        complete = self.source(text="Example <strong>caption</strong>")["nodes"]
        self.assertEqual(reftest.caption(nodes, [{}] * 5), reftest.caption(complete, [{}] * 3))
        self.assertEqual(nodes[2]["offsets"], [0, 0])

    def test_no_inference_for_ambiguous_or_executable_trees(self):
        for name, html in [("test.xhtml", "<p>caption<div></div>"),
                           ("test.xht", "<div><div></div>"),
                           ("test.html", "<div><div>"),
                           ("test.html", "<p>caption <em><div></div>"),
                           ("test.html", "<div><script>change();</script>"),
                           ("test.html", "<div onload='change()'>"),
                           ("test.html", "loose<div>"),
                           ("test.html", "<div><style>div{display:grid}")]:
            path = self.grid / name
            path.write_text(html, encoding="utf-8")
            with self.subTest(html=html), self.assertRaises(ValueError):
                reftest.source(path, self.grid)


if __name__ == "__main__":
    unittest.main()
