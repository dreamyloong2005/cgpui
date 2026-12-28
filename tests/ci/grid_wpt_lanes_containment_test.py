"""Cross-suite size-contained lane paint checks must have independent inputs."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, lanes_containment, protocol, reftest
from grid_wpt_support import lanes_containment_resize

GRID = corpus.CACHE / "upstream" / corpus.GRID


def node(parent=-1, text=""):
    return dict(parent=parent, tag="div", text=text, attrs={}, line=1)


class LaneContainmentTest(unittest.TestCase):
    def setUp(self):
        self.target = {"display": "grid-lanes", "contain": "size", "contain-intrinsic-width": "96px",
                       "contain-intrinsic-height": "27px", "background-color": "rgb(5, 1, 8)"}
        self.ref = {"height": "27px", "background-color": "rgb(5, 1, 8)"}

    def pair(self, change=None, flush=False):
        return lanes_containment.pair([node()], [self.target], [node()], [self.ref | (change or {})],
                                      "ref.html", flush)

    def test_width_and_height_override_separate_axes(self):
        self.assertEqual(self.pair()["context"]["width"], 784)
        self.assertEqual(self.pair(flush=True)["context"]["width"], 800)
        for value in ("min-content", "max-content", "fit-content"):
            self.target["width"] = value
            check = self.pair()
            self.assertNotIn("width", check["context"])
            self.assertIn(value, check["declarations"])
        self.target.update(width="23px", height="9px")
        ctx = self.pair()["context"]
        self.assertEqual((ctx["inner_width"], ctx["inner_height"], ctx["width"], ctx["height"]),
                         (96, 27, 23, 9))

    def test_mismatched_reference_does_not_change_native_request(self):
        a = self.pair()
        b = self.pair({"width": "783px"})
        self.assertEqual(protocol.request(0, a), protocol.request(0, b))
        value = "0 0 784 27 5 1 8"
        self.assertEqual(reftest.compare(a, value)["status"], "passed")
        self.assertEqual(reftest.compare(b, value)["differing_pixels"], 27)
        self.target["contain-intrinsic-height"] = "19px"
        self.assertNotEqual(protocol.request(0, a), protocol.request(0, self.pair()))

    def test_frame_and_text_paint_are_not_dropped(self):
        frame = {"width": "max-content", "border-left-style": "solid", "border-left-width": "3px"}
        nodes = [node(), node(0)]
        row = lanes_containment.pair(nodes, [frame, self.target], nodes, [frame, self.ref | {"width": "96px"}],
                                     "ref.html", False)
        self.assertTrue(row["context"]["max_content_frame"])
        self.assertEqual(row["context"]["border_left"], 3)
        self.assertNotIn("width", row["children"][0])
        self.assertEqual(row["expected_rectangles"], [[0, 0, 3, 27, 0, 0, 0], [3, 0, 96, 27, 5, 1, 8]])
        pair = lanes_containment.pair([node(text="Blue")], [self.target], [node(text="Pink")], [self.ref],
                                      "ref.html", False)
        self.assertEqual(pair["children"][0]["text_char_0"], ord("B"))
        self.assertEqual(pair["reference_case"]["children"][0]["text_char_0"], ord("P"))
        self.assertEqual(reftest.compare(pair, "", [("ok", "")])["status"], "failed")

    def test_unsupported_shapes_are_not_silently_flattened(self):
        for change in ({"display": "inline-grid-lanes"}, {"contain-intrinsic-height": "auto 50px"},
                       {"height": "100%"}, {"width": "-5px"}, {"writing-mode": "vertical-lr"},
                       {"position": "relative"}, {"opacity": "0.8"}, {"::after": {}}, {"contain": "layout"}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                lanes_containment.pair([node()], [self.target | change], [node()], [self.ref], "ref.html", False)
        with self.assertRaises(ValueError):
            self.pair({"background-color": "transparent"})
        with self.assertRaises(ValueError):
            self.pair({"width": "max-content"})
        with self.assertRaises(ValueError):
            lanes_containment.pair([node(), node()], [{}, self.target], [node()], [self.ref], "ref.html", False)

    @unittest.skipUnless((GRID / "../css-sizing/contain-intrinsic-size").is_dir() and cascade.browser_path(),
                         "requires upgraded WPT cache and CSS cascade")
    def test_real_pairs(self):
        names = [f"grid-lanes/intrinsic-sizing/grid-lanes-contain-intrinsic-size-{i:03}.html"
                 for i in (*range(1, 8), 12, 13)]
        files = inventory.inventory(GRID, names)
        checks = reftest.collect(GRID, files, names, cascade.browser_path())
        for n in names:
            row, = checks[n]
            self.assertEqual(row["kind"], "reftest", row)
            self.assertTrue(row["context"]["lane_containment"])
            self.assertEqual(row["reference"], files[n]["references"][0])
        self.assertTrue(checks[names[1]][0]["context"]["max_content_frame"])
        self.assertIn("reference_case", checks[names[5]][0])
        self.assertEqual(checks[names[6]][0]["children"][0]["border_left"], 7)

    @unittest.skipUnless((GRID / "../../common/reftest-wait.js").is_file(), "requires pinned helper")
    def test_full_mutation_program_and_verified_helper(self):
        name = lanes_containment_resize.NAME
        html = (GRID / name).read_text(encoding="utf8")
        with tempfile.TemporaryDirectory() as tmp:
            grid = Path(tmp) / corpus.GRID
            source = grid / name
            source.parent.mkdir(parents=True)
            helper = grid.parents[1] / "common/reftest-wait.js"
            helper.parent.mkdir()
            helper.write_bytes((GRID / "../../common/reftest-wait.js").read_bytes())
            source.write_text(html, encoding="utf8")
            row = lanes_containment_resize.source(source, grid)
            self.assertEqual(row["nodes"][-1]["resize_containment"], ("77px", "88px"))
            for old, new in (("takeScreenshot", "skip"), ("77px", "auto"), ("#border {", "#other {"),
                             ("changeStyle));", "changeStyle)); execute();"), ('id=target', 'id=other'),
                             ('<script>', '<script onload="bad()">'), ("class=", "id="),
                             ("contain: size", "contain: size !important")):
                source.write_text(html.replace(old, new), encoding="utf8")
                with self.subTest(old=old), self.assertRaises(ValueError):
                    lanes_containment_resize.source(source, grid)
            source.write_text(html, encoding="utf8")
            helper.write_bytes(b"modified")
            with self.assertRaisesRegex(ValueError, "untrusted"):
                lanes_containment_resize.source(source, grid)

    @unittest.skipUnless((GRID / "../../common/reftest-wait.js").is_file() and cascade.browser_path(),
                         "requires pinned helper and CSS cascade")
    def test_external_bitmap_and_wait_program(self):
        names = [lanes_containment_resize.NAME.replace("011", "010"), lanes_containment_resize.NAME]
        checks = reftest.collect(GRID, inventory.inventory(GRID, names), names, cascade.browser_path())
        image, = checks[names[0]]
        self.assertEqual(image["property"], "lane-bitmap")
        self.assertEqual(image["reference_case"]["property"], "bitmap-reference")
        resized, = checks[names[1]]
        box, = resized["children"]
        self.assertEqual((box["inner_width"], box["inner_height"], box["updated_width"], box["updated_height"]),
                         (55, 66, 77, 88))


if __name__ == "__main__":
    unittest.main()
