"""Verify crash fixtures keep their actual native sizing/placement inputs."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support.corpus import CACHE
from grid_wpt_support import crash_containment as triggers
from grid_wpt_support.crashtests import collect
from grid_wpt_support.protocol import flatten


class CrashAdapterTest(unittest.TestCase):
    @unittest.skipUnless((CACHE / "upstream/css/css-grid").is_dir(), "requires local WPT cache")
    def test_containment_uses_visible_head_text_and_retained_mutations(self):
        base = CACHE / "upstream/css/css-grid"
        rows = collect(base, triggers.DIGESTS, None)
        for path, (row,) in rows.items():
            self.assertEqual(row["property"], "content-crash", path)
            self.assertEqual(row["kind"], "crash")
        for name, op, links in ((triggers.REFLOW, "append-head", 0), (triggers.APPEND, "append-root", 2)):
            row, = rows[name]
            self.assertEqual(row["underlying"], op)
            head, body, inserted = row["children"]
            self.assertEqual(len(head["children"]), links+2)
            self.assertIn("document.", head["children"][-1]["children"][0]["declarations"])
            self.assertIn("subgrid", inserted["template"])
            self.assertEqual(body["margin_left"], 8)
        change, = rows[triggers.PAINT][0]["children"]
        self.assertEqual([child.get("declarations") for child in flatten([change]) if child.get("block_text")],
                         ["one", "two"])
        self.assertEqual(rows[triggers.PAINT][0]["to"], "contain:paint")
        self.assertIn("grid:subgrid [x] / subgrid [x]", rows[triggers.STATIC][0]["children"][0]["template"])
        self.assertTrue(rows[triggers.EMBED][0]["children"][-1]["absolute"])
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / triggers.PAINT
            path.parent.mkdir()
            path.write_bytes((base / triggers.PAINT).read_bytes().replace(b"1px", b"2px"))
            self.assertEqual(collect(Path(tmp), [triggers.PAINT], None)[triggers.PAINT][0]["kind"], "unsupported")

    def parse(self, source):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            name = "case-crash.html"
            (root / name).write_text(source, encoding="utf-8")
            result, = collect(root, [name], None)[name]
            return result

    def test_repeat_and_named_implicit_position_reach_native_parser(self):
        row = self.parse("""
            <div id="a"><div id="b"></div></div>
            <style>#a { display: grid; grid: repeat(2,0) / auto-flow; }
                   #b { grid-column-start: custom-ident; }</style>""")
        self.assertEqual(row["kind"], "crash")
        self.assertEqual(row["expected"], ["no crash"])
        self.assertIn("grid:repeat(2,0) / auto-flow", row["declarations"])
        self.assertEqual(row["children"], [{"declarations": "grid-column-start:custom-ident"}])

    def test_min_content_wrapper_and_fractional_flex_factors(self):
        row = self.parse("""
            <style>#grid { display:grid; grid-template-columns:0.2fr 0.2fr 0.2fr; column-gap:5px }
                   #child { grid-column: span 3; width: 11px; height: 10px }</style>
            <div style="width:min-content"><div id="grid"><div id="child"></div></div></div>""")
        self.assertIn("min-content", row["adaptation"])
        self.assertIn("inline-size:min-content", row["declarations"])
        self.assertIn("0.2fr 0.2fr 0.2fr", row["declarations"])
        self.assertNotIn("width", row["context"])
        self.assertEqual(row["children"], [
            dict(declarations="grid-column:span 3", width=11, height=10)])

    def test_fixed_descendant_contributes_instead_of_setting_item_width(self):
        row = self.parse("""
            <style>#grid { display:grid; grid-template-columns:1fr; width:fit-content }
                   #grid > div {height:50px} #grid > div > div {height:50px}
                   .wide {width:100px} .narrow {width:40px}</style>
            <div id="grid">
              <div><div class="wide"></div></div><div><div class="narrow"></div></div>
            </div>""")
        self.assertIn("inline-size:fit-content", row["declarations"])
        wide, narrow = row["children"]
        self.assertNotIn("width", wide)
        self.assertEqual((wide["min_content"], narrow["max_content"]), (100, 40))

    def test_preserve_shared_axis_and_absolute_position(self):
        row = self.parse("""
            <style>.grid {display:grid} .child {position:relative;
              grid-template-columns:subgrid repeat(auto-fill, [x])}</style>
            <div class="grid"><div class="grid child">
              <div style="position:absolute;grid-column:x"></div>
            </div></div>""")
        child, leaf = flatten(row["children"])
        self.assertEqual(child["child_count"], 1)
        self.assertIn("subgrid repeat(auto-fill, [x])", child["template"])
        self.assertTrue(leaf["absolute"])
        self.assertEqual(leaf["declarations"], "grid-column:x")

    def test_unsupported_does_not_become_empty_layout(self):
        grid = '<div style="display:grid;grid-template-columns:1fr"><div></div></div>'
        for source in ("<script>void 0</script>" + grid, '<body onload="x()">' + grid,
                       "<style>body {display:grid}</style>" + grid,
                       '<div style="width:min-content">' + grid + grid + "</div>",
                       '<div style="display:flex">' + grid + "</div>", grid + grid,
                       grid.replace("1fr", "repeat(2147483647,1fr)"),
                       '<div style="display:grid">' * 32 + grid + "</div>" * 32,
                       grid.replace("<div>", '<div style="position:sticky">'),
                       grid.replace("1fr", "1fr;contain:strict"),
                       grid.replace("1fr", "var(--tracks)"), "<div></div>",
                       grid.replace("<div>", "<div>text"),
                       grid.replace("<div>", '<div style="position:absolute">')):
            with self.subTest(source=source):
                self.assertEqual(self.parse(source)["kind"], "unsupported")

    @unittest.skipUnless((CACHE / "upstream/css/css-grid").is_dir(), "requires local WPT cache")
    def test_pinned_layout_paths(self):
        base = CACHE / "upstream/css/css-grid"
        names = ["grid-definition/grid-repeat-out-of-bounds-crash.html",
                 "subgrid/crashtests/nested-row-subgrids-intrinsic-sizing.html",
                 "subgrid/crashtests/subgrid-with-atuo-repeat-crash.html"]
        names.extend(f"subgrid/crashtests/subgridded-axis-auto-repeater-{i:03}.html"
                     for i in range(1, 4))
        for stem, count in (("flexible-column-track-intrinsic-sizing", 4),
                            ("flexible-tracks-spanning-item-intrinsic-sizing", 5)):
            names.extend(f"layout-algorithm/{stem}-{i:03}-crash.html"
                         for i in range(1, count + 1))
        rows = collect(base, names, None)
        for name in names:
            row, = rows[name]
            self.assertEqual(row["kind"], "crash", (name, row))
        self.assertEqual(len(list(flatten(rows[names[1]][0]["children"]))), 4)


if __name__ == "__main__":
    unittest.main()
