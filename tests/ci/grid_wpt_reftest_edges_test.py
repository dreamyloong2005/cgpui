"""Dynamic item checks must retain both flushes, paint and the independent underlay."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import boxes, protocol, reftest, reftest_edges, reftest_resize

DOC = """<div><div></div></div><div><div id="item"></div></div>
<script>item.offsetLeft; item.style.margin = "100%";
item.offsetLeft; item.style.margin = "50%";</script>"""


class EdgeReflowTest(unittest.TestCase):
    def source(self, html=DOC):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "test.html"
            path.write_text(html, encoding="utf8")
            return reftest_edges.source(path, Path(tmp))

    def test_reject_partial_or_additional_programs(self):
        for html in (DOC.replace("item.offsetLeft;", "", 1), DOC.replace("100%", "50%"),
                     DOC.replace("</script>", "update();</script>"), DOC + "<script></script>",
                     DOC.replace("id=", "onclick='update()' id="), DOC.replace("margin", "height", 1),
                     DOC.replace('id="item"', 'id="different"')):
            with self.subTest(html=html), self.assertRaises(ValueError):
                self.source(html)

    def test_retained_item_and_occluded_red_box(self):
        src = self.source()
        green, red = "rgb(0, 128, 0)", "rgb(255, 0, 0)"
        square = {"background-color": green, "width": "100px", "height": "100px"}
        leaf = {"min-width": "25px", "min-height": "25px"}
        def child(ink, margin):
            return {**leaf, "background-color": ink,
                    **{"margin-" + k: margin for k in ("top", "right", "bottom", "left")}}
        styles = [square | {"position": "absolute", "z-index": "-1"}, child(red, "50px"),
                  {"display": "grid", "width": "100px"}, child(green, "50%")]
        def build():
            return reftest_edges.request(src["nodes"], styles, src["nodes"][:1], [square],
                                         "ref.html", src["edge_changes"], reftest.build, reftest.caption)
        check = build()
        self.assertEqual(check["underlying"], "margin:100%")
        self.assertEqual(check["to"], "margin:50%")
        self.assertIn(protocol.encode("margin:100%"), protocol.request(0, check))
        self.assertEqual(reftest.compare(check, "")["differing_pixels"], 625)
        self.assertEqual(reftest.compare(check, "50 50 25 25 0 128 0")["status"], "passed")
        styles[-1]["margin-top"] = "40%"
        with self.assertRaisesRegex(ValueError, "restored"):
            build()

    def test_subgrid_target_must_be_unique_and_retain_the_authored_change(self):
        html = """<div><div><div id="target"></div></div>
        <script>document.body.offsetTop;
        document.getElementById('target').style.width = '96px';</script>"""
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "test.html"
            path.write_text(html, encoding="utf8")
            src = reftest_resize.source(path, Path(tmp))
            styles = [{"display": "grid", "width": "min-content"},
                      {"display": "grid", "grid-template-columns": "subgrid"},
                      {"width": "33px", "background-color": "rgb(0, 128, 0)"}]
            ref = [{"width": "96px", "height": "32px", "background-color": "rgb(0, 128, 0)"}]
            check = reftest_resize.nested(src["nodes"], styles, src["nodes"][:1], ref, "ref.html",
                                          src["resize"], False, reftest.build, reftest.caption)
            self.assertEqual(check["children"][0]["children"][0]["width"], 33)
            self.assertEqual(check["to"], "width:96px")
            for bad in (html.replace("<div>", '<div id="target">', 1),
                        html.replace("document.body.offsetTop;", ""), html + "<span></span>"):
                path.write_text(bad, encoding="utf8")
                with self.assertRaises(ValueError):
                    reftest_resize.source(path, Path(tmp))

    def test_percentage_insets_cannot_freeze_content_minimum(self):
        b = boxes.dimensions({"min-height": "20px", "padding-top": "15%", "margin-top": "1px",
                              "min-width": "20px", "padding-left": "5px"})
        self.assertIn("min-height:20px", b["declarations"])
        self.assertNotIn("min_height", b)
        self.assertEqual(b["min_width"], 25)

    def test_descendant_height_flush_preserves_clip_minima_and_wrapper(self):
        html = """<div><div><div><div><div id="inner"></div></div></div></div></div>
        <script>document.body.offsetHeight;
        document.getElementById('inner').style.height = '97px';</script>"""
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "dynamic-subgridded-item-height.html"
            path.write_text(html, encoding="utf8")
            src = reftest_resize.source(path, Path(tmp))
            frame = {"width": "81px", "height": "97px", "background-color": "rgb(255, 0, 0)"}
            item = {"background-color": "rgb(0, 128, 0)"}
            styles = [frame, {"display": "grid", "grid-template-columns": "81px"},
                      {"display": "grid", "grid-template-columns": "subgrid",
                       "overflow-x": "clip", "overflow-y": "clip"}, item, {}]
            def build():
                return reftest_resize.nested(src["nodes"], styles, src["nodes"][:1], [frame | item],
                                             "ref", src["resize"], False, reftest.build, reftest.caption)
            row = build()
            self.assertEqual(row["context"]["width"], 81)
            self.assertEqual(row["context"]["changed_child_height"], 97)
            self.assertTrue(row["context"]["change_descendant"])
            sub, = row["children"]
            self.assertTrue(sub["hidden"])
            self.assertFalse(sub["scrollable_x"] or sub["scrollable_y"])
            self.assertEqual(reftest.compare(row, "0 0 81 96 0 128 0")["differing_pixels"], 81)
            styles[-1]["height"] = "1px"
            with self.assertRaises(ValueError):
                build()
            path.write_text(html.replace("offsetHeight", "clientHeight"), encoding="utf8")
            with self.assertRaises(ValueError):
                reftest_resize.source(path, Path(tmp))
