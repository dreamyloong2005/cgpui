"""Intrinsic gallery: preserve authored sources, native measurements and every paint command."""
from copy import deepcopy
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, lanes_visual as visual, lanes_visual_source as source
from grid_wpt_support import lanes_visual_paint as paint, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
GALLERY = GRID / "grid-lanes/intrinsic-sizing"
FONT = {"font-family": "monospace", "font-size": "15px", "line-height": "15px"}


def panel(lanes):
    nodes = [dict(tag="grid", text="", attrs={}, line=1, parent=-1, visual_units={}),
             dict(tag="item", text="5 5", attrs={}, line=2, parent=0, visual_units={"height": "2ch"})]
    root = FONT | visual.MARGINS | {"display": "inline-grid-lanes" if lanes else "inline-grid",
                                   "::before": visual.COUNTER, "vertical-align": "top",
                                   "grid-template-rows": "1fr 2fr", "column-gap": "2px"}
    leaf = FONT | {"height": "123px", "writing-mode": "vertical-rl", "text-orientation": "sideways",
                   "background-color": "rgb(42, 31, 20)"}
    return nodes, [root, leaf]


class VisualPanelsTest(unittest.TestCase):
    def test_native_ch_preserves_row_label_and_never_uses_cssom_advance(self):
        test, ref = panel(True), panel(False)
        ref[0][0]["visual_units"] = {"grid-template-rows": "repeat(2,2ch)"}
        ref[1][0]["grid-template-rows"] = "repeat(2, 123px)"
        ref[1][1]["visibility"] = "hidden"
        saved = deepcopy((test, ref))
        case, = visual.requests(*test, *ref, "ref")
        self.assertEqual((test, ref), saved)
        self.assertEqual(case["context"]["grid_profile"], 1)
        self.assertNotIn("grid_profile", case["reference_case"]["context"])
        self.assertTrue(case["context"]["lane_native_ch"])
        self.assertTrue(case["context"]["lane_tree"])
        self.assertNotIn("lane_tree", case["reference_case"]["context"])
        self.assertIn("repeat(2,2ch)", case["reference_case"]["declarations"])
        self.assertIn("1fr 2fr", case["declarations"])
        label, = case["children"]
        self.assertEqual(label["lane_ch_height"], 2)
        self.assertNotIn("height", label)
        self.assertTrue(label["vertical_rl"] and label["sideways"])
        self.assertTrue(case["reference_case"]["children"][0]["visibility_hidden"])
        ref[1][1]["height"] = "12px"
        other, = visual.requests(*test, *ref, "ref")
        self.assertEqual(protocol.request(0, case["reference_case"]), protocol.request(0, other["reference_case"]))

    def test_ahem_only_hidden_reference_still_contributes(self):
        nodes, styles = panel(False)
        for css in styles:
            css["font-family"] = "Ahem"
        styles[1].update(visibility="hidden", opacity="0.5")
        ref = visual._panel(nodes, styles)
        label, = ref["children"]
        self.assertEqual(label["min_content"], 15)
        self.assertEqual(label["max_content"], 45)
        self.assertEqual(label["height"], 30)
        self.assertTrue(label["visibility_hidden"])
        self.assertNotIn("lane_native_ch", ref["context"])
        del styles[1]["visibility"]
        with self.assertRaises(ValueError):
            visual._panel(nodes, styles)

    def test_only_paired_wrappers_and_unaltered_counter_shells(self):
        for i, change in ((0, {"::before": {}}), (0, {"margin-top": "2px"}),
                          (0, {"vertical-align": "baseline"}), (0, {"display": "grid"}),
                          (1, {"position": "relative"}),
                          (1, {"line-height": "12px"}), (1, {"opacity": "0.5"})):
            ref = panel(False)
            ref[1][i].update(change)
            with self.subTest(change=change), self.assertRaises(ValueError):
                visual.requests(*panel(True), *ref, "ref")
        ref = panel(False)
        ref[0][0]["gap_before"] = True
        with self.assertRaises(ValueError):
            visual.requests(*panel(True), *ref, "ref")
        with self.assertRaises(ValueError):
            visual.shell([{"wrapper": [{}, {}]}])
        with self.assertRaises(ValueError):
            visual.shell([{}])

    def test_authenticates_sheet_and_rejects_scripting_or_unreviewed_css(self):
        with tempfile.TemporaryDirectory() as temp:
            page = Path(temp) / "sample.html"
            sheet = page.parent / source.SHEET
            sheet.parent.mkdir()
            sheet.write_text("grid { width: 0px }")
            page.write_text(f'<style>@import "{source.SHEET}";</style><grid><item>1</item></grid>')
            with self.assertRaisesRegex(ValueError, "unverified"):
                source.source(page, page.parent)
            page.write_text(page.read_text()+"<script>0</script>")
            with self.assertRaisesRegex(ValueError, "static"):
                source.source(page, page.parent)
            page.write_text('<grid><item lang="jp">5</item></grid>')
            with self.assertRaisesRegex(ValueError, "attribute"):
                source.source(page, page.parent)
        for q in ("grid { width: 2ch !important }", "section { color:red }",
                  "grid:hover { height: 0 }", "item { width: calc(1em + var(--foo)) }"):
            with self.subTest(css=q), self.assertRaises(ValueError):
                source._rules(q)

    def test_exact_trace_rejects_even_tiny_paint_or_mask_changes(self):
        case, = visual.requests(*panel(True), *panel(False), "ref")
        frame = ("30 50 : 0 0 30 1 0 0 0 0 49 30 1 0 0 0 0 1 1 48 0 0 0 29 1 1 48 0 0 0 "
                 "1 1 14.5625 15 42 31 20 G 35 1 3 4 1 1 0 0 255 ff G 35 1 4 4 1 1 0 0 255 fe")
        self.assertEqual(reftest.compare(case, frame, [("ok", frame)])["status"], "passed")
        for altered in (frame.replace("14.5625", "14.562501"), frame.replace("255 ff", "255 fd"),
                        frame.replace("30 50 :", "31 50 :"), frame.rsplit(" G", 1)[0]):
            self.assertEqual(reftest.compare(case, altered, [("ok", frame)])["status"], "failed")
        blank = frame.rsplit(" G", 1)[0]
        self.assertEqual(reftest.compare(case, blank, [("ok", blank)])["status"], "failed")

    def test_only_disjoint_atoms_may_commute(self):
        a, b = ((0, 0, 2.5, 4), (1, 2, 3), None), ((2.5, 0, 2, 4), (4, 5, 6), None)
        c = ((2.4, 0, 2, 4), (4, 5, 6), None)
        self.assertTrue(paint._same([a, b], [b, a]))
        self.assertFalse(paint._same([a, c], [c, a]))
        self.assertFalse(paint._same([a, b], [b, a, b]))

    def test_fractional_text_frame_accepts_only_complete_byte_identical_traces(self):
        case, = visual.requests(*panel(True), *panel(False), "ref")
        case.pop("intrinsic_gallery")
        for c in (case, case["reference_case"]):
            c["context"].update(fill_r=0, fill_g=0, fill_b=0)
        case["context"]["lane_flow"] = True
        frame = ("30 50.25 : 0 0 30 50.25 0 0 0 0 49 30 1 0 0 0 0 1 1 48 0 0 0 29 1 1 48 0 0 0 "
                 "1 1 14.5625 15 42 31 20 G 35 1 3 4 1 1 0 0 255 ff G 35 1 4 4 1 1 0 0 255 fe")
        self.assertEqual(reftest.compare(case, frame, [("ok", frame)])["status"], "passed")
        for changed in (frame.replace("14.5625", "14"), frame.replace("255 fe", "255 ff")):
            self.assertNotEqual(reftest.compare(case, frame, [("ok", changed)])["status"], "passed")
        for bad in (frame.rsplit(" G", 1)[0], frame.replace("3 4 1 1", "801 4 1 1")):
            self.assertNotEqual(reftest.compare(case, bad, [("ok", bad)])["status"], "passed")

    @unittest.skipUnless((GALLERY / source.SHEET).exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_every_gallery_panel_and_hidden_item_reaches_native_protocol(self):
        paths = sorted(GALLERY.glob("grid-lanes-intrinsic-sizing-*.html"))
        docs = {p.name: dict(source.source(p, GRID), lanes=True) for p in paths}
        styles = dict(zip(docs, cascade.computed_styles(list(docs.values()), cascade.browser_path()), strict=True))
        for css in styles.values():
            visual.shell(css)
        count = 0
        for name, doc in docs.items():
            if name.endswith("-ref.html"):
                continue
            target = name[:-5]+"-ref.html"
            ref = docs[target]["nodes"]
            with self.subTest(name=name):
                cases = visual.requests(doc["nodes"], styles[name], ref, styles[target], target)
                count += len(cases)
                self.assertEqual(len(cases), sum(n["tag"] == "grid" for n in doc["nodes"]))
                self.assertEqual(sum(len(c["reference_case"]["children"]) for c in cases),
                                 sum(n["tag"] == "item" for n in ref))
                for c in cases:
                    self.assertNotEqual(protocol.request(0, c), protocol.request(0, c["reference_case"]))
        self.assertEqual(count, 305)


if __name__ == "__main__":
    unittest.main()
