"""Single-column table item geometry and ordered reflow paint comparison."""
from copy import deepcopy
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import evaluate, inventory, programs, protocol, reftest, table_items
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


class TablePaintTest(unittest.TestCase):
    def test_only_verified_documents(self):
        for name in table_items.DIGESTS:
            with tempfile.TemporaryDirectory() as tmp:
                path = Path(tmp) / name
                path.write_text("<script>test(()=>assert_true(true));</script>")
                with self.subTest(name=name), self.assertRaisesRegex(ValueError, "unreviewed"):
                    table_items.cases(path)

    def test_geometry_and_paint_remain_native(self):
        folder = ROOT / "tests/ui"
        host = (folder / "grid_wpt_table_item.hpp").read_text(encoding="utf8")
        paint = (folder / "grid_wpt_table_paint.hpp").read_text(encoding="utf8")
        layout = (folder / "grid_wpt_table.hpp").read_text(encoding="utf8")
        self.assertIn("GridIntrinsicMeasurement", host)
        self.assertIn("make_unique<LabelElement>", host)
        self.assertIn("constrain_size(natural, input.constraints)", host)
        self.assertNotIn("400", host)
        self.assertIn("root.paint(list)", paint)
        self.assertIn("g.device_origin", paint)
        self.assertIn("root.child()->set_grid_placement", layout)
        self.assertNotIn("reference_case", layout)
        self.assertIn("measured_bounds(root)", layout)

    def test_native_reference_must_match_ink_and_background_not_only_bounds(self):
        ref = dict(kind="reftest", property="table-item", context=dict(fill_r=0, fill_g=255, fill_b=0),
                   phases=1, underlying="A", children=[dict()], expected=[])
        row = dict(ref, context=dict(ref["context"], narrow_vw=50), phases=3, reference_case=ref)
        full = "800 32 800 32"
        frames = full + " 400 32 400 32 " + full
        rect = ";R 0 0 800 32 0 1 0"
        text = ";T 10 8 12 16 0 0 0 41 6d6f6e6f 16 700 1"
        glyph = " 1 0 1 10 8 12 12 0 0 0 0 636f6465"
        actual = frames + rect + text + glyph
        target = full + rect + text + glyph
        passed = evaluate.compare(row, ("ok", actual), [("ok", target)])
        self.assertEqual(passed["status"], "passed", passed)
        self.assertNotIn("636f6465", str(passed))
        self.assertNotIn("differing_pixels", passed)
        for answers in ([], [("error", target)], [("ok", "")], [("ok", actual)],
                        [("ok", target.replace(";R 0 0", ";R 0 1"))],
                        [("ok", target.replace("10 8 12 12", "11 8 12 12"))],
                        [("ok", target.replace(" 41 ", " 42 "))]):
            self.assertEqual(evaluate.compare(row, ("ok", actual), answers)["status"], "failed")
        for bad in (actual.replace("400", "800"), frames + rect, frames + rect + text,
                    actual.replace("10 8 12 12", "nan 8 12 12"), full + rect + text + glyph):
            with self.subTest(bad=bad):
                result = evaluate.compare(row, ("ok", bad), [("ok", target)])
                self.assertEqual(result["status"], "failed")


@unittest.skipUnless((GRID / table_items.STATIC).exists(), "pinned WPT cache not populated")
class TableProgramTest(unittest.TestCase):
    def test_one_anonymous_cell_caption_only_and_caption_with_cell(self):
        path = GRID / table_items.STATIC
        rows = programs.extract(path, path.name, dict(type="testharness"))
        self.assertEqual([r["underlying"] for r in rows], ["table cell", "caption", "caption\x1etable cell"])
        self.assertEqual([len(r["children"][0]["children"]) for r in rows], [1, 1, 2])
        self.assertEqual(rows[0]["children"][0]["children"][0]["spacing"], 0)
        self.assertEqual(rows[2]["children"][0]["children"][1]["spacing"], 2)
        src = path.read_text(encoding="utf8")
        altered = table_items.static_cases(src.replace("offsetWidth, 400", "offsetWidth, 415"))
        for r, other in zip(rows, altered, strict=True):
            self.assertEqual([(c["key"], c["value"], c["index"]) for c in r["checks"]],
                             [("width", 400, 1), ("height", 400, 1)])
            self.assertNotEqual(r["checks"], other["checks"])
            self.assertEqual(protocol.request(0, r), protocol.request(0, other))
        for source in (src.replace("<td>", "<td colspan=2>"),
                       src.replace('class="item"', 'class="another"'),
                       src.replace("t.offsetHeight", "t.clientHeight")):
            with self.assertRaises(ValueError):
                table_items.static_cases(source)

    def test_four_independent_native_references(self):
        files = inventory.inventory(GRID, list(table_items.DIGESTS))
        dynamic = sorted(table_items.DYNAMIC)
        result = reftest.collect(GRID, files, dynamic, None)
        for i, name in enumerate(dynamic, 1):
            row, = result[name]
            target = row["reference_case"]
            self.assertEqual((row["kind"], row["property"]), ("reftest", "table-item"))
            self.assertEqual(row["reference"], name.replace(".html", "-ref.html"))
            self.assertEqual(target["phases"], 1)
            self.assertNotEqual(protocol.request(0, row), protocol.request(0, target))
            self.assertIsNot(row["children"], target["children"])
            self.assertEqual(target["to"], "")
            self.assertNotIn("narrow_vw", target["context"])
            table, = row["children"]
            if i == 2:
                self.assertEqual((row["phases"], table["declarations"], row["to"]),
                                 (2, "min-height:500px", "min-height:100px"))
                self.assertEqual(target["children"][0]["declarations"], "min-height:100px")
                self.assertTrue(table["children"][0]["caption"])
            else:
                self.assertEqual((row["phases"], row["context"]["narrow_vw"]), (3, 50))
            if i == 1:
                self.assertEqual(table["margin_top"], 100)
            if i >= 3:
                self.assertIn("height:100%", table["declarations"])
                self.assertEqual(table["padding_top"], 100)
                self.assertEqual("width:500px" in table["declarations"], i == 4)
            unrelated = deepcopy(files)
            unrelated[name]["references"] = [dynamic[(i+1) % 4]]
            bad, = reftest.collect(GRID, unrelated, [name], None)[name]
            self.assertEqual(bad["kind"], "unsupported")

    def test_never_ignore_a_second_row_or_mutation(self):
        path = GRID / "table-grid-item-dynamic-002.html"
        source = path.read_text(encoding="utf8")
        for before, after in (("</thead>", "<tr><th>X</th></tr></thead>"),
                              ("table.style.minHeight", "table.style.height"),
                              ("</script>", "evil();</script>")):
            with self.subTest(after=after), self.assertRaises(ValueError):
                table_items.dynamic_case(source.replace(before, after), True)


if __name__ == "__main__":
    unittest.main()
