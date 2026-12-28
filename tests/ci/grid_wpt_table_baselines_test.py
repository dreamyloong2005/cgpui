"""No precomputed baselines or offsets in native table requests."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import geometry, protocol, table_baselines
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
NAMES = list(table_baselines.DIGESTS)
EXAMPLE = """<style>
.target { display:grid; grid-auto-flow:column; justify-items:start; position:relative; }
.target > div, .target td { font-size:22px; line-height:0; }
.target table { border-spacing:0; }
.target td { padding:4px; min-width:3px; min-height:5px; }
.target caption { margin:8px; block-size:15px; }
.target span { display:inline-block; width:1em; height:1em; }
</style>
<body onload="checkLayout('.target > *')">
<div class="target" style="align-items:last baseline;">
  <div data-offset-y="678"><span></span></div>
  <table data-offset-y="312">
    <caption>header</caption>
    <tr style="vertical-align:baseline;">
      <td style="font-size:19px;"><span></span><br><span></span></td>
      <td><span></span></td>
    </tr>
    <tr>
      <td style="border:solid 20px;"></td>
      <td></td>
    </tr>
  </table>
</div>"""


class BaselineTableTest(unittest.TestCase):
    def test_native_request_is_independent_of_assertions(self):
        original, = table_baselines.extract(EXAMPLE)
        altered, = table_baselines.extract(EXAMPLE.replace("678", "5").replace("312", "1"))
        self.assertNotEqual(original["checks"], altered["checks"])
        self.assertEqual(protocol.request(0, original), protocol.request(0, altered))
        self.assertIn("align-items:last baseline", original["declarations"])
        peer, table = original["children"]
        self.assertEqual(peer["inline_atom_em"], 22)
        self.assertEqual((table["table_rows"], table["table_columns"]), (2, 2))
        self.assertEqual((table["cell_padding"], table["cell_min_inline"]), (4, 3))
        self.assertEqual((table["caption_size"], table["caption_margin"]), (15, 8))
        self.assertTrue(table["caption_before"] and "caption_after" not in table)
        self.assertTrue(table["aligned_0"] and not table["aligned_1"])
        self.assertEqual([table[f"lines_{i}"] for i in range(4)], [2, 1, 0, 0])
        self.assertEqual([table[f"font_{i}"] for i in range(4)], [19, 22, 22, 22])
        self.assertEqual(table["border_2"], 20)
        self.assertFalse(any("baseline" in k for item in (peer, table) for k in item))

    def test_unsupported_markup_and_styles_do_not_silently_drop_assertions(self):
        for before, after in (('data-offset-y="678"', ""), ("<td>", '<td colspan="2">'),
                              ("<td></td>", ""), ("<br>", " "), ("line-height:0", "line-height:2"),
                              ("<td></td>", "<td>x</td>"), ("width:1em", "width:2em"),
                              ("border-spacing:0", "border-spacing:1px"), ("<caption>", '<caption style="width:10px">'),
                              ("<span>", '<span data-expected-width="123">'), ("<tr>", '<tr style="height:50px">')):
            with self.subTest(before=before, after=after), self.assertRaises(ValueError):
                table_baselines.extract(EXAMPLE.replace(before, after, 1))

    def test_modified_document_cannot_enter_the_adapter(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / NAMES[0]
            path.parent.mkdir()
            path.write_text(EXAMPLE + "<script>alert(1)</script>")
            result, = geometry.collect(Path(tmp), [NAMES[0]], None)[NAMES[0]]
            self.assertEqual(result["kind"], "unsupported")
            self.assertIn("unreviewed", result["reason"])

    def test_host_is_separate_from_grid_and_the_protocol(self):
        folder = ROOT / "tests/ui"
        source = (folder / "grid_wpt_table_rows.hpp").read_text(encoding="utf8")
        self.assertIn("table_metrics(const Box&", source)
        self.assertIn("row_size - min_edge", source)
        self.assertNotIn("data-offset", source)
        self.assertNotIn("align-items", source)
        self.assertNotIn("row_size", (folder / "grid_wpt_boxes.hpp").read_text(encoding="utf8"))

    @unittest.skipUnless((GRID / NAMES[0]).exists(), "pinned WPT cache not populated")
    def test_pinned_tables_cover_every_offset_in_three_writing_modes(self):
        data = geometry.collect(GRID, NAMES, None)
        self.assertEqual([len(data[name]) for name in NAMES], [4, 2, 2])
        for index, name in enumerate(NAMES):
            source = (GRID / name).read_text(encoding="utf8")
            self.assertEqual(source.count("data-offset-"), sum(len(c["checks"]) for c in data[name]))
            for n, c in enumerate(data[name]):
                self.assertEqual([a["index"] for a in c["checks"]], [1, 2])
                self.assertEqual([a["key"] for a in c["checks"]], ["x" if index else "y"] * 2)
                self.assertIn(("last" if n % 2 else "first") + " baseline", c["declarations"])
                table = c["children"][1]
                self.assertEqual((table["vertical"], table["vertical_rl"]), (index > 0, index == 1))
                self.assertEqual("caption_after" in table, n < 2)
                self.assertEqual(table["table_columns"], 2 if n < 2 else 3)


if __name__ == "__main__":
    unittest.main()
