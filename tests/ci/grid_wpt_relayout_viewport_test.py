"""Coverage for all nested query and baseline mutation phases."""
from copy import deepcopy
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import evaluate, programs, protocol, relayout, relayout_viewport
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


class ResizeGuardTest(unittest.TestCase):
    def test_neither_arbitrary_scripts_nor_substitute_iframes(self):
        for name in (relayout.NESTED_QUERY, relayout.INLINE_RESIZE):
            with self.subTest(name=name), tempfile.TemporaryDirectory() as tmp:
                path = Path(tmp) / name
                path.parent.mkdir(exist_ok=True)
                path.write_text("<iframe src='other'></iframe>")
                with self.assertRaisesRegex(ValueError, "unreviewed"):
                    relayout.cases(path, name)

    def test_native_hosts_measure_descendant_geometry_and_cached_baseline(self):
        folder = ROOT / "tests/ui"
        query = (folder / "grid_wpt_relayout_query.hpp").read_text(encoding="utf8")
        self.assertIn("measured->layout_bounds()", query)
        self.assertIn("queried->layout_bounds()", query)
        self.assertIn("width_ < hide_below_", query)
        self.assertLess(query.index("GridElement root("), query.index("while (std::getline(widths"))
        self.assertNotIn("150", query)
        inline = (folder / "grid_wpt_relayout_inline.hpp").read_text(encoding="utf8")
        self.assertIn("grid.block_baseline(true)", inline)
        self.assertIn("block.place_layout(", inline)
        self.assertIn("block.layout_bounds()->origin.y", inline)
        after_span = inline.split("line.children().push_back", 1)[1]
        self.assertIn("place_inline_line(", after_span)
        self.assertNotIn("->layout(", after_span)


@unittest.skipUnless((GRID / relayout.NESTED_QUERY).exists(), "pinned WPT cache not populated")
class ResizeProgramsTest(unittest.TestCase):
    def case(self, name):
        row, = programs.extract(GRID / name, name, dict(type="testharness"))
        self.assertEqual(row["kind"], "relayout")
        self.assertNotIn("cssom_helper", row)
        self.assertEqual(evaluate.compare(row, ("ok", row["expected"][0]), [])["status"], "passed")
        for bad in (row["expected"][0][:-1], row["expected"][0][:-1]+"1"):
            self.assertEqual(evaluate.compare(row, ("ok", bad), [])["status"], "failed")
        return row

    def test_real_column_subgrid_and_eleven_nested_grids(self):
        row = self.case(relayout.NESTED_QUERY)
        self.assertEqual((row["property"], row["phases"], row["assertions"]),
                         ("query-resize", 21, 42))
        self.assertEqual(row["expected"], ["100 0" + " 200 10 100 0"*10])
        self.assertEqual(list(map(float, row["to"].split("\x1e"))), [100]+[200, 100]*10)
        sub, = row["children"]
        self.assertIn("grid-template-columns:subgrid", sub["template"])
        for _ in range(11):
            sub, = sub["children"]
            self.assertEqual(sub["template"], "display:grid")
        box, host = sub["children"]
        self.assertEqual((box["width"], box["height"], host["width_percent"]), (100, 20, 100))
        panel, = host["children"]
        self.assertEqual((panel["height"], panel["hide_below"]), (10, 150))
        original = protocol.request(0, row)
        panel["hide_below"] = 201
        self.assertNotEqual(original, protocol.request(0, row))

    def test_inline_block_three_phases_use_real_aspect_ratio(self):
        row = self.case(relayout.INLINE_RESIZE)
        self.assertEqual((row["property"], row["phases"], row["assertions"]),
                         ("inline-baseline", 3, 3))
        self.assertEqual(row["context"], dict(frame_width=400, frame_height=100, new_height=150))
        self.assertEqual(row["expected"], ["0 0 0"])
        self.assertEqual(row["children"], [dict(declarations="aspect-ratio:2", height=40)])
        other = deepcopy(row)
        other["children"][0]["height"] = 4
        self.assertNotEqual(protocol.request(0, row), protocol.request(0, other))

    def test_authored_assertions_never_cross_the_wire(self):
        for name, parse, check in (
                (relayout.NESTED_QUERY, relayout_viewport.query, "container.offsetWidth, 100"),
                (relayout.INLINE_RESIZE, relayout_viewport.inline, "inlineblock.offsetTop, 0")):
            original = self.case(name)
            src = (GRID / name).read_text(encoding="utf8")
            with tempfile.TemporaryDirectory() as tmp:
                path = Path(tmp) / name
                path.parent.mkdir(exist_ok=True)
                path.write_text(src.replace(check, check[:-1] + "7"), encoding="utf8")
                altered = parse(path)
                self.assertNotEqual(original["expected"], altered["expected"])
                self.assertEqual(protocol.request(0, original), protocol.request(0, altered))
                with self.assertRaisesRegex(ValueError, "unreviewed"):
                    relayout.cases(path, name)

    def test_only_supported_mutations_and_queries_are_consumed(self):
        for name, parse, changes in (
                (relayout.NESTED_QUERY, relayout_viewport.query, [
                    ("width < 150px", "width <= 150px"),
                    ("'</div>'.repeat(11)", "'</div>'.repeat(9)"),
                    ("grid.style.width", "grid.style.height"),
                    ("panel.offsetHeight", "panel.clientHeight")]),
                (relayout.INLINE_RESIZE, relayout_viewport.inline, [
                    ("class=grid", "class=row"), ("'span'", "'img'"),
                    ("inlineblock.offsetTop", "inlineblock.offsetLeft")])):
            src = (GRID / name).read_text(encoding="utf8")
            with tempfile.TemporaryDirectory() as tmp:
                path = Path(tmp) / name
                path.parent.mkdir(exist_ok=True)
                for before, after in changes:
                    with self.subTest(after=after), self.assertRaises(ValueError):
                        path.write_text(src.replace(before, after), encoding="utf8")
                        parse(path)


if __name__ == "__main__":
    unittest.main()
