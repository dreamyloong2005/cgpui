"""Physical scrollbar frames, independent block references and offset replay."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import cascade, document_scroll, grid_scroll, inventory, protocol, reftest, scrolled_grid
from grid_wpt_support import item_scroll, scroll_iframes, subgrid_scroll, window_scroll
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
AUTO = "grid-model/grid-areas-overflowing-grid-container-001.html"
SQUARE = dict(width="100px", height="100px", selected=True)
PORT = SQUARE | {"overflow-x": "auto", "overflow-y": "auto", "background-color": "rgb(0, 128, 0)"}
TRACKS = PORT | {"display": "grid", "grid-template-rows": "110px", "grid-template-columns": "90px"}


def div(parent=-1, **kw):
    return dict(tag="div", parent=parent, text="", attrs={}, line=1) | kw


def auto(spacer, block=PORT):
    return grid_scroll.requests([div()], [TRACKS], [div(), div(0)], [block, spacer], "match", AUTO)[0]


class GridScrollportTest(unittest.TestCase):
    def test_spacer_controls_expectation_not_native_layout(self):
        a = auto(dict(SQUARE, width="90px", height="110px"))
        b = auto(dict(SQUARE, width="70px", height="110px"))
        self.assertEqual(protocol.request(0, a), protocol.request(0, b))
        self.assertEqual(a["expected_frame"], [100, 100, 0, 0, 83, 87, 90, 110, 1, 1, 0, 0, 0])
        self.assertEqual(b["expected_frame"], [100, 100, 0, 0, 83, 100, 83, 110, 0, 1, 0, 0, 0])
        value = "100 100 0 0 83 87 90 110 1 1 0 0 0 : 0 0 83 87 0 128 0"
        self.assertEqual(reftest.compare(a, value)["status"], "passed")
        self.assertEqual(reftest.compare(b, value)["status"], "failed")
        for src, dst in [("110", "109"), ("110", "nan"), ("1 1", "0 1"), ("0 :", "1 :"),
                         ("83 87 0", "82 87 0"), ("128", "127"), ("83 87 0", "84 87 0"),
                         ("0 0 83 87 0 128 0", ""), ("128", "0.1")]:
            with self.subTest(change=dst):
                self.assertEqual(reftest.compare(a, value.replace(src, dst))["status"], "failed")
        for spacer in (dict(SQUARE, color="red"), dict(SQUARE, position="absolute"), {}):
            with self.assertRaises(ValueError):
                auto(spacer)
        with self.assertRaises(ValueError):
            auto(SQUARE, {k: v for k, v in PORT.items() if k != "overflow-y"})

    def test_unknown_scroll_program_is_not_an_inert_diagram(self):
        with tempfile.TemporaryDirectory() as tmp:
            for name in scrolled_grid.REVIEWED:
                path = Path(tmp) / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text("<div></div><script>scrollTo(0,1)</script>", encoding="utf-8")
                with self.assertRaisesRegex(ValueError, "unreviewed"):
                    reftest.fixture_input(name, Path(tmp), False)

    def test_scrolled_labels_and_every_target_are_required(self):
        nodes = [div(text="label"), div(attrs={"class": "scrolledDiv", "data-scroll-top": "10",
                                               "data-scroll-left": "60"}), div(1), div(2)]
        css = [{}, SQUARE | {"overflow-x": "hidden", "overflow-y": "hidden"},
               {"display": "grid", "width": "fit-content", "grid-template-rows": "repeat(2, 100px)",
                "grid-template-columns": "repeat(2, 60px)"}, {"background-color": "rgb(0, 128, 0)"}]
        ref = [nodes[0], div()]
        styles = [{}, SQUARE | css[-1]]
        row, = scrolled_grid.offsets(nodes, css, ref, styles, "match")
        self.assertEqual(row["context"]["scroll_left"], 60)
        self.assertEqual(row["expected_frame"][-2:], [20, 10])
        value = "100 100 0 0 100 100 120 200 0 0 0 20 10 : 0 0 100 100 0 128 0"
        self.assertEqual(reftest.compare(row, value)["status"], "passed")
        self.assertEqual(reftest.compare(row, value.replace("20 10 :", "20 9 :"))["status"], "failed")
        for label in [div(text="other"), div(), div(text="label", tag="span")]:
            with self.assertRaises(ValueError):
                scrolled_grid.offsets(nodes, css, [label, div()], styles, "match")
        for target in [div(), div(tag="span", attrs=nodes[1]["attrs"]), div(text="untranslated")]:
            with self.assertRaises(ValueError):
                scrolled_grid.offsets([nodes[0], target, *nodes[2:]], css, ref, styles, "match")

    def test_iframe_srcdoc_never_runs_or_ignores_external_content(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "outer.html"
            for markup in ['<iframe src="a"></iframe>', '<iframe></iframe>',
                           '<iframe width="10px" height="100px" srcdoc="a" onload="bad()"></iframe>']:
                path.write_text(markup, encoding="utf-8")
                with self.assertRaises(ValueError):
                    scroll_iframes._outer(path.parent, path.name)
            for src in ["<img src='a'>", "<iframe></iframe>", "<script>bad()</script>",
                        "<div onfocus='foo()'></div>", "<div>unmodeled text</div>"]:
                with self.assertRaises(ValueError):
                    scroll_iframes._inner(path, src)

    @unittest.skipUnless((GRID / AUTO).exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_pinned_body_reflow_and_iframe_clipping(self):
        names = [document_scroll.NAME, *sorted(scroll_iframes.NAMES)]
        refs = [row["references"][0] for row in inventory.inventory(GRID, names).values()]
        results = reftest.collect(GRID, inventory.inventory(GRID, names+refs), names, cascade.browser_path())
        document, = results[document_scroll.NAME]
        self.assertEqual(document["property"], "grid-scroll-document")
        self.assertEqual(document["reference_case"]["property"], "grid-scroll-document-block")
        self.assertIn("margin-left:auto", document["children"][0]["declarations"])
        self.assertNotIn("width", document["context"])
        for name, count in zip(names[1:], (2, 2, 4), strict=True):
            self.assertEqual(len(results[name]), count, name)
            for row in results[name]:
                self.assertEqual(row["property"], "grid-panel")
                self.assertIn(row["clip"], ([200, 100], [300, 120]))
                self.assertTrue(row["expected_rectangles"])
                self.assertNotEqual(reftest.compare(row, "200 100 50 : 0 0 100 100 255 0 0")["status"], "passed")

    @unittest.skipUnless((GRID / AUTO).exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_pinned_scrollable_minimum_and_subgrid_metrics(self):
        names = [item_scroll.AHEM, item_scroll.FLEX, subgrid_scroll.PADDING, subgrid_scroll.STICKY]
        refs = [row["references"][0] for row in inventory.inventory(GRID, names).values()]
        results = reftest.collect(GRID, inventory.inventory(GRID, names+refs), names, cascade.browser_path())
        for name, modes in ((item_scroll.FLEX, ["visible", "auto", "hidden"]),
                            (item_scroll.AHEM, ["hidden", "scroll", "auto", "visible"])):
            self.assertEqual([row["item_overflow"] for row in results[name]], modes)
            for row, mode in zip(results[name], modes, strict=True):
                word, = row["children"]
                self.assertEqual(bool(word.get("clip_word")), mode != "visible")
                self.assertEqual(bool(word.get("scrollable_x")), mode != "visible")
                if name == item_scroll.AHEM:
                    value = "50 50 40 : 0 0 50 50 0 0 0"
                    self.assertEqual(reftest.compare(row, value)["status"] == "passed", mode != "visible")
                else:
                    self.assertEqual(row["reference_case"]["property"], "overflow-flex")
        case, = results[subgrid_scroll.PADDING]
        group, = case["children"]
        self.assertTrue(group["hidden"] and group["scrollable_y"])
        self.assertEqual(group["padding_left"], 60)
        self.assertIn("text_char_61", group["children"][0])
        self.assertIn("subgrid", group["template"])
        self.assertNotIn("subgrid", case["reference_case"]["children"][0]["template"])
        case, = results[subgrid_scroll.STICKY]
        self.assertEqual(case["reference_case"]["property"], "sticky-block")
        self.assertEqual(case["children"][0]["children"][0]["sticky_height"], 600)
        self.assertNotIn("sticky_y", case["children"][0]["children"][0])

    @unittest.skipUnless((GRID / AUTO).exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_absolute_item_inside_stretched_flex_child(self):
        files = inventory.inventory(GRID, [item_scroll.ABSOLUTE])
        result = reftest.collect(GRID, files, [item_scroll.ABSOLUTE], cascade.browser_path())
        row, = result[item_scroll.ABSOLUTE]
        self.assertEqual(row["context"]["available_width"], 100)
        self.assertIn("inline-size:fit-content", row["declarations"])
        self.assertTrue(row["children"][0]["clip_word"])
        self.assertEqual(reftest.compare(row, "100 100 80 : 0 0 100 99 0 128 0")["status"], "failed")

    @unittest.skipUnless((GRID / AUTO).exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_pinned_window_scroll_positions_and_table_layers(self):
        names = [window_scroll.BORDER, window_scroll.TABLE]
        refs = [row["references"][0] for row in inventory.inventory(GRID, names).values()]
        results = reftest.collect(GRID, inventory.inventory(GRID, names+refs), names, cascade.browser_path())
        border, = results[window_scroll.BORDER]
        self.assertEqual(border["panel_offset"], dict(shift_x=8, shift_y=-142))
        self.assertEqual(border["expected_frame"], [100, 200])
        self.assertEqual(border["expected_rectangles"][-1], [8, 0, 100, 58, 0, 128, 0])
        table, = results[window_scroll.TABLE]
        self.assertEqual(table["expected_frame"], [800, 600, 0, 0, 800, 600, 1500, 1500, 0, 0, 0, 392, 467])
        self.assertEqual(len(table["children"]), 9)
        self.assertEqual(len(table["expected_rectangles"]), 13)
        self.assertNotEqual(reftest.compare(table, "800 600 0 0 800 600 1500 1500 0 0 0 392 467 : "
                                                   "0 0 800 600 128 128 128")["status"], "passed")

    @unittest.skipUnless((GRID / AUTO).exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_pinned_scroll_frames_keep_every_panel(self):
        counts = {f"grid-model/grid-areas-overflowing-grid-container-00{i}.html": 1 for i in [1,2,3,4,5,6,9]}
        counts.update({f"grid-model/grid-overflow-padding-00{i}.html": 1 for i in (1, 2)})
        counts.update({f"grid-model/grid-container-scrollbar-{mode}001.html": 12
                       for mode in ("", "vertical-lr-", "vertical-rl-")})
        counts.update({scrolled_grid.FLOAT: 1, grid_scroll.INLINE: 4, "grid-overflow-001.html": 10,
                       "abspos/positioned-grid-items-026.html": 1,
                       "grid-model/grid-scrolled-painting-001.html": 8,
                       "grid-model/grid-scrolled-painting-overflow-001.html": 6})
        names = list(counts)
        refs = [row["references"][0] for row in inventory.inventory(GRID, names).values()]
        results = reftest.collect(GRID, inventory.inventory(GRID, names+refs), names, cascade.browser_path())
        for name, count in counts.items():
            rows = results[name]
            self.assertEqual(len(rows), count, name)
            for index, row in enumerate(rows):
                self.assertEqual(row["kind"], "reftest", name)
                self.assertEqual(row["panel_index"], index)
                if name == scrolled_grid.FLOAT:
                    self.assertEqual(row["reference_case"]["property"], "grid-scroll-block")
                    self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))
                else:
                    self.assertTrue(row["expected_rectangles"])
                    self.assertEqual(len(row["expected_frame"]), 13)
        signed = results["grid-overflow-001.html"]
        self.assertEqual(signed[1]["expected_frame"][-2:], [-57, 33])
        self.assertEqual(signed[3]["expected_frame"][-2:], [-37, -53])
        self.assertEqual(signed[8]["expected_frame"][-2:], [37, -53])
        self.assertEqual(signed[9]["expected_frame"][-2:], [37, 53])


if __name__ == "__main__":
    unittest.main()
