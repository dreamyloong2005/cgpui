"""Static reference paint projections without any browser, network or WPT script."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support.fixtures import Fixture
from grid_wpt_support.reference import rectangles

GREEN = "rgb(0, 128, 0)"


def box(width, height, color=GREEN, **extra):
    return {"width": f"{width}px", "height": f"{height}px", "background-color": color, **extra}


def project(html, styles):
    with tempfile.TemporaryDirectory() as tmp:
        source = Path(tmp) / "diagram.html"
        source.write_text(html, encoding="utf-8")
        fixture = Fixture(source, source.parent)
        return rectangles(fixture.nodes, styles)


class ReferenceTest(unittest.TestCase):
    def test_square_after_paragraphs(self):
        html = ("<p>No <strong>red</strong>.</p><p>Green square</p>"
                "<div></div><script>document.body.replaceChildren()</script>")
        for size in (17, 100, 200):
            self.assertEqual(project(html, [{}, {}, {}, box(size, size)]),
                             [[0, 0, size, size, 0, 128, 0]])

    def test_absolute_overlays_and_flow(self):
        html = "<div><div></div><div></div></div><div></div>"
        relative = box(100, 100, position="relative")
        relative["margin-bottom"] = "12px"
        paints = project(html, [relative,
                                box(80, 80, "rgb(0,0,255)", position="absolute",
                                    left="20px", top="10px"),
                                box(80, 80, "rgb(255, 255, 0)", position="absolute",
                                    left="25px", top="30px"), box(10, 10, position="relative")])
        self.assertEqual(paints, [[0, 0, 100, 100, 0, 128, 0],
                                  [20, 10, 80, 80, 0, 0, 255],
                                  [25, 30, 80, 80, 255, 255, 0],
                                  [0, 112, 10, 10, 0, 128, 0]])

    def test_positioned_block_paints_after_static_siblings(self):
        self.assertEqual(project("<div></div><div></div>", [
            box(12, 12, position="relative", top="12px"),
            box(12, 12, "rgb(0,0,255)")]),
            [[0, 12, 12, 12, 0, 0, 255], [0, 12, 12, 12, 0, 128, 0]])

    def test_solid_frame_and_auto_width(self):
        parent = {"width": "20px", "padding-left": "3px", "box-sizing": "border-box",
                  "border-top-width": "4px", "border-top-style": "solid"}
        paints = project("<div><div></div></div>",
                         [parent, {"height": "11px", "background-color": GREEN}])
        self.assertEqual(paints, [[0, 0, 20, 4, 0, 0, 0], [3, 4, 17, 11, 0, 128, 0]])

    def test_contiguous_ahem_squares_only(self):
        html = ("<div>\n<span>B</span><span>Y</span>\n<br/>"
                "\n<span>L</span><span>M</span>\n</div>")
        font = {"font-family": "Ahem", "font-size": "12px", "line-height": "12px"}
        styles = [font] + [dict(font, display="inline", color=color) for color in
                           ("rgb(0,0,255)", "rgb(255,255,0)", GREEN,
                            "rgb(0,255,0)", "rgb(255,0,255)")]
        self.assertEqual(project(html, styles), [
            [0, 0, 12, 12, 0, 0, 255], [12, 0, 12, 12, 255, 255, 0],
            [0, 12, 12, 12, 0, 255, 0], [12, 12, 12, 12, 255, 0, 255]])
        with self.assertRaises(ValueError):
            project(html.replace("</span><span>", "</span> <span>"), styles)

    def test_fixed_flex_pair_and_noncollapsing_margins(self):
        markup = "<div><div></div><div></div></div>"
        for mode, x, y in (("row", 70, 0), ("column", 0, 50)):
            parent = {"display": "flex", "width": "90px", "height": "60px",
                      "flex-direction": mode, "justify-content": "space-between"}
            a = project(markup, [parent, box(15, 8), box(20, 10)])
            self.assertEqual(a[-1][:4], [x, y, 20, 10])
            with self.assertRaises(ValueError):
                project(markup, [parent, box(90, 60), box(20, 10)])
        markup = "<div><div></div></div>"
        parent = {"width": "90px", "padding-top": "3px"}
        item = {**box(20, 10), "margin-left": "auto", "margin-top": "8px"}
        self.assertEqual(project(markup, [parent, item])[0][:4], [70, 11, 20, 10])
        with self.assertRaises(ValueError):
            project(markup, [{"width": "90px"}, item])

    def test_nonoverlapping_floats(self):
        markup = "<div><div></div><div></div><div></div></div>"
        styles = [{"width": "50px", "padding-top": "2px"}, box(15, 5, float="left"),
                  box(35, 5, float="left"), {**box(50, 8), "margin-top": "7px"}]
        self.assertEqual([r[:4] for r in project(markup, styles)],
                         [[0, 9, 50, 8], [0, 2, 15, 5], [15, 2, 35, 5]])
        for mutation in ({"width": "36px"}, {"height": "10px"}):
            with self.assertRaises(ValueError):
                project(markup, [*styles[:2], styles[2] | mutation, styles[3]])

    def test_no_unknown_geometry_or_text(self):
        for html, styles in [
            ("<div>Word</div>", [box(10, 10)]),
            ("<div></div>", [box(10, 10, display="grid")]),
            ("<div></div>", [box(10, 10, transform="matrix(1,0,0,1,5,6)")]),
            ("<div></div>", [box(10, 10, "rgba(0,0,0,0.5)")]),
            ("<div></div>", [{"width": "50%", "height": "10px", "background-color": GREEN}]),
            ("<div><div></div></div>", [{}, box(10, 10, position="absolute")]),
            ("<p>No drawing</p>", [{}]),
        ]:
            with self.subTest(styles=styles), self.assertRaises(ValueError):
                project(html, styles)


if __name__ == "__main__":
    unittest.main()
