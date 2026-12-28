"""Check preservation of crash inputs, not just a successful host exit."""
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import crash_lanes as lanes, crash_mutations as ordinary, crashtests, protocol
from grid_wpt_support import crash_table_cell as table
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


def collect(root, name):
    row, = crashtests.collect(root, [name], None)[name]
    return row


class CrashDispatchTest(unittest.TestCase):
    def parse(self, source, name="test-crash.html"):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(source.encode())
            return collect(root, name)

    def test_nested_subgrid_label(self):
        source = ('<div style="display:grid"><div style="display:grid;grid-template-columns:subgrid">'
                  '<div style="grid-column:2">A5</div></div></div>')
        row = self.parse(source)
        self.assertEqual(row["kind"], "crash")
        item, = row["children"][0]["children"]
        self.assertEqual(item, dict(text_em=16, text_char_0=65, text_char_1=53, declarations="grid-column:2"))
        for altered in (source.replace("subgrid", "auto"), source.replace("A5", "A 5"),
                        source.replace("A5", "A"*49), source.replace("A5", "A5<div></div>"),
                        source.replace("grid-column:2", "width:100px")):
            with self.subTest(altered=altered):
                self.assertEqual(self.parse(altered)["kind"], "unsupported")

    def test_table_cell_reflow_requires_the_ordered_three_flushes(self):
        flush = "document.documentElement.offsetHeight;"
        source = ('<script>function boom() {' + flush +
                  'document.getElementsByTagName("table")[0].style.inlineSize = "2px";' + flush +
                  'document.getElementsByTagName("td")[0].style.display = "inline-grid";' + flush +
                  '}</script><body onload="boom();">'
                  '<table style="writing-mode:vertical-rl;table-layout:fixed">'
                  '<caption style="float:inline-end">C D</caption>'
                  '<tbody><tr><td></td></tr></tbody></table><div style="height:1900px"></div></body>')
        with patch.object(table, "DIGEST", sha256(source.encode()).hexdigest()):
            row = self.parse(source, table.NAME)
            self.assertEqual((row["property"], row["underlying"]), ("table-cell-crash", "C D"))
            self.assertEqual((row["context"]["next_inline"], row["children"][0]["height"]), (2, 1900))
            self.assertEqual(self.parse(source + "<script></script>", table.NAME)["kind"], "unsupported")
        for bad in (source.replace(flush, "", 1), source.replace("inline-end", "inline-start"),
                    source.replace("<td>", "<td>text"), source.replace("inline-grid", "grid")):
            with self.subTest(bad=bad), patch.object(table, "DIGEST", sha256(bad.encode()).hexdigest()):
                self.assertEqual(self.parse(bad, table.NAME)["kind"], "unsupported")

    def test_binding_stays_separate_and_digest_covers_scripts_and_style(self):
        source = ('<div style="width:80px;--size:17px"><div style="display:grid-lanes;'
                  'grid-lanes:repeat(auto-fill, var(--size))"><div></div></div></div>')
        with patch.dict(lanes.DIGESTS, {lanes.BOUND: sha256(source.encode()).hexdigest()}):
            row = self.parse(source, lanes.BOUND)
            self.assertEqual(row["property"], "bound-template")
            self.assertEqual(row["to"], "--size:17px")
            self.assertIn("var(--size)", row["declarations"])
            for modified in (source.replace("17px", "18px"), source + "<script>foo()</script>"):
                self.assertEqual(self.parse(modified, lanes.BOUND)["kind"], "unsupported")
        for name in (*ordinary.DIGESTS, *lanes.DIGESTS):
            with self.subTest(name=name):
                self.assertIn("unreviewed", self.parse(source, name)["reason"])


@unittest.skipUnless(GRID.is_dir(), "requires local WPT cache")
class PinnedCrashTest(unittest.TestCase):
    def checked(self, name):
        row = collect(GRID, name)
        self.assertEqual(row["kind"], "crash", name)
        self.assertEqual(row["expected"], ["no crash"])
        # Native layout never receives a reference answer.
        self.assertEqual(protocol.request(0, row), protocol.request(0, dict(row, expected=[])))
        return row

    def test_table_keeps_the_float_and_mutates_only_after_resize(self):
        row = self.checked(table.NAME)
        self.assertEqual(row["declarations"], "writing-mode:vertical-rl")
        self.assertEqual(row["to"], "display:inline-grid")
        self.assertEqual(row["underlying"], "A B")
        self.assertTrue(row["context"]["fixed_table"] and row["context"]["float_end"])
        self.assertEqual(row["context"]["next_inline"], 1)
        self.assertEqual(row["children"], [dict(declarations="", height=3000)])

    def test_every_lane_keyword_reaches_the_native_style(self):
        row = self.checked(lanes.KEYWORDS)
        self.assertEqual(row["to"], "row column normal fill-reverse track-reverse")
        self.assertEqual(row["property"], "lane-direction-writes")

    def test_auto_fit_retains_all_siblings_before_removal(self):
        row = self.checked(lanes.AUTO)
        self.assertEqual(row["property"], "lane-auto-fit")
        plain, flexible, mixed, positioned, floating, updated = row["children"]
        self.assertEqual(plain["width"], 500)
        self.assertIn("repeat(auto-fit, minmax(100px, 1fr))", flexible["template"])
        self.assertIn("50px repeat(auto-fit, 100px) 20px", mixed["template"])
        self.assertTrue(positioned["relative"])
        self.assertTrue(positioned["children"][0]["absolute"])
        self.assertEqual(floating["float_room"], 784)
        self.assertNotIn("width", floating)
        self.assertTrue(updated["remove_first"])
        self.assertEqual([len(b["children"]) for b in row["children"]], [0, 0, 0, 1, 0, 1])
        self.assertNotIn("absolute", updated["children"][0])

    def test_nested_axes_and_baselines(self):
        base = self.checked(lanes.BASELINE)
        self.assertEqual(base["declarations"], "display:inline grid-lanes")
        start, subgrid = base["children"]
        self.assertEqual(start["declarations"], "place-self:first baseline")
        self.assertIn("grid:subgrid / subgrid", subgrid["template"])
        wrong = self.checked(lanes.WRONG)
        nested, = wrong["children"]
        self.assertIn("grid-template-rows:subgrid [x] [x] [x] [x] repeat(auto-fill, [y])", nested["template"])

    def test_no_adapter_substitution_or_clamping(self):
        bound = self.checked(lanes.BOUND)
        self.assertEqual(bound["to"], "--size:60px")
        self.assertIn("repeat(auto-fill, var(--size))", bound["declarations"])
        self.assertEqual(bound["context"]["width"], 300)
        self.assertEqual(bound["children"], [dict(width=50, height=30, declarations="")])
        large = self.checked(lanes.LARGE)
        self.assertEqual(large["to"], "--columns:1;--rows:2147483647")
        self.assertIn("repeat(var(--rows), auto)", large["declarations"])
        self.assertEqual([c["text_char_0"] for c in large["children"]], [97, 98])
        row = self.checked(ordinary.ORDER)
        self.assertEqual(row["children"][1]["declarations"], "order:-17014118346")

    def test_external_resize_keeps_anchored_descendant(self):
        row = self.checked(ordinary.SHRINK)
        self.assertEqual(row["underlying"], "resize")
        self.assertEqual(row["context"], dict(initial_count=2, available_width=360, next_width=300))
        first, _ = row["children"]
        self.assertTrue(first["block_anchor"])
        positioned, = first["children"]
        self.assertEqual(positioned, dict(absolute=True, declarations="grid-column:1 / 7",
                                          left=0, right=0, top=0, bottom=0))

    def test_positioned_flex_ancestry_is_not_flattened_into_grid(self):
        row = self.checked(ordinary.FLEX)
        self.assertEqual(row["property"], "nested-flex")
        self.assertTrue(row["context"]["relative_flex"])
        block, flex, positioned = protocol.flatten(row["children"])
        self.assertEqual(block, dict(block_anchor=True, child_count=1))
        self.assertEqual(flex, dict(flex_host=True, child_count=1))
        self.assertEqual(positioned, dict(absolute=True, declarations=""))

    def test_retained_grid_mutations_have_initial_state(self):
        row = self.checked(ordinary.REPLACE)
        self.assertEqual((row["underlying"], row["context"]["initial_count"]), ("replace-last", 2))
        first, old, new = row["children"]
        self.assertNotEqual(first, old)
        self.assertEqual(old, new)
        row = self.checked(ordinary.APPEND)
        self.assertEqual((row["underlying"], row["context"]["initial_count"]), ("append", 2))
        self.assertEqual([bool(c.get("absolute")) for c in row["children"]], [False, True, False, True])
        row = self.checked(ordinary.LIMIT)
        self.assertEqual((row["underlying"], row["to"]), ("placement", "max-width:100%"))
        self.assertEqual(row["children"], [dict(declarations="grid-row:1 / 2")])

    def test_fixed_and_auto_positioning_and_intrinsic_wrapping(self):
        absolute, fixed = self.checked(ordinary.POSITION)["children"]
        self.assertFalse(absolute["fixed"])
        self.assertTrue(fixed["fixed"])
        self.assertTrue(absolute["viewport_cb"] and fixed["viewport_cb"])
        ratio, inline = self.checked(ordinary.INLINE)["children"]
        self.assertIn("aspect-ratio:1", ratio["declarations"])
        self.assertEqual(ratio["height_percent"], 100)
        self.assertEqual((inline["min_content"], inline["max_content"]), (20, 40))
        self.assertEqual(self.checked(ordinary.FLUSH)["children"][0]["width"], 10)


if __name__ == "__main__":
    unittest.main()
