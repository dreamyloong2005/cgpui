"""Grid-lanes absolute positioning: independent geometry and mutation guards."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import cascade, inventory, lanes_position as position, protocol, reftest
from grid_wpt_support import lanes_position_panels as panels
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
BASE = position.PREFIX + "column-grid-lanes-oof-"
REVERSE = BASE + "track-reverse-001.tentative.html"
PANEL = panels.OUTLINE | {"width": "200px", "height": "100px"}
TRACKS = PANEL | {"display": "grid-lanes", "grid-template-columns": "80px",
                  "grid-lanes-direction": "column track-reverse"}
RED = panels.FONT | {"position": "absolute", "width": "20px", "height": "20px",
                     "background-color": "rgb(255, 0, 0)", "top": "0px"}


def div(parent=-1, text=""):
    return dict(tag="div", line=1, text=text, parent=parent, attrs={})


def sample(target, source=TRACKS):
    tree = [div(), div(0)]
    return position.requests(tree, [source, RED], tree, [PANEL, target], "match", REVERSE)[0]


def stream(rectangles):
    return " ".join(str(v) for rect in rectangles for v in rect)


class LanePositionTest(unittest.TestCase):
    def test_reference_is_independent_and_every_box_required(self):
        row = sample(dict(RED, right="0px"))
        other = sample(dict(RED, right="1px"))
        self.assertEqual(protocol.request(0, row), protocol.request(0, other))
        self.assertEqual(row["expected_boxes"], [[0, 0, 200, 100], [180, 0, 20, 20]])
        good = stream(row["expected_boxes"])
        self.assertEqual(reftest.compare(row, good)["status"], "passed")
        self.assertEqual(reftest.compare(other, good)["status"], "failed")
        for bad in ("", "0 0 200 100", good+" 0", good.replace("180", "nan"), good.replace("180", "179.9"),
                    good.replace("100", "99"), good.replace("20", "-1")):
            self.assertEqual(reftest.compare(row, bad)["status"], "failed", bad)
        row["reference_case"] = row.copy()
        self.assertEqual(reftest.compare(row, good, [("ok", good)])["status"], "failed")
        self.assertEqual(reftest.compare(row, good)["status"], "failed")

    def test_rejects_ambiguous_offsets_and_unmatched_paint(self):
        target = dict(RED, right="0px")
        for bad in (RED, dict(target, left="0px"), target | {"background-color": "rgb(0, 128, 0)"},
                    target | {"z-index": "1"}, target | {"position": "fixed"}):
            with self.assertRaises(ValueError):
                sample(bad)
        for value in ("normal", "row track-reverse", "column fill-reverse"):
            with self.assertRaisesRegex(ValueError, "reversal"):
                sample(target, TRACKS | {"grid-lanes-direction": value})
        with self.assertRaises(ValueError):
            position.requests([div(), div(0, "X")], [TRACKS, RED], [div(), div(0)], [PANEL, target], "match", REVERSE)

    def test_sources_require_reviewed_program_and_current_direction(self):
        with tempfile.TemporaryDirectory() as tmp:
            grid = Path(tmp)
            (grid/position.PREFIX).mkdir(parents=True)
            for name in position.HASHES:
                (grid/name).write_text("<div></div><script>bad()</script>", encoding="utf-8")
                with self.assertRaisesRegex(ValueError, "unreviewed"):
                    reftest.fixture_input(name, grid, True)
            prefix = "<style>div { outline: 1px solid black; "
            suffix = "grid-auto-flow: row-reverse; }</style><div></div>"
            current = "grid-lanes-direction: column track-reverse; "
            (grid/REVERSE).write_text(prefix+current+suffix, encoding="utf-8")
            result = reftest.fixture_input(REVERSE, grid, True)
            self.assertIn(current.strip(), result["css"])
            self.assertNotIn("grid-auto-flow", result["css"])
            for markup in (prefix+suffix, prefix+current.replace("column", "row")+suffix,
                           prefix+current+suffix.replace("row", "column"), prefix+current+suffix+"<script>bad()</script>",
                           prefix.replace("black", "red")+current+suffix):
                (grid/REVERSE).write_text(markup, encoding="utf-8")
                with self.assertRaises(ValueError):
                    reftest.fixture_input(REVERSE, grid, True)

    @unittest.skipUnless((GRID/REVERSE).is_file() and cascade.browser_path(), "requires WPT and Chromium")
    def test_every_pinned_panel_and_dynamic_operand(self):
        paths = sorted(p.relative_to(GRID).as_posix() for p in (GRID/position.PREFIX).glob("*.html"))
        files = inventory.inventory(GRID, paths)
        names = [n for n in paths if files[n]["type"] == "reftest"]
        self.assertEqual(len(names), 36)
        results = reftest.collect(GRID, files, names, cascade.browser_path())
        self.assertEqual(sum(map(len, results.values())), 46)
        for name in names:
            for index, row in enumerate(results[name]):
                self.assertEqual(row["kind"], "reftest", name)
                self.assertEqual(row["panel_index"], index)
                self.assertEqual(row["context"]["grid_profile"], 1)
                if "reference_case" in row:
                    match = row["reference_case"]
                    self.assertEqual(match["property"], "lane-position-grid")
                    self.assertNotEqual(protocol.request(0, row), protocol.request(0, match))
                    self.assertEqual(reftest.compare(row, "", [("ok", "")])["status"], "failed")
                elif row["property"] == "lane-position":
                    target = row["expected_boxes"]
                    self.assertEqual(reftest.compare(row, stream(target[:-1]))["status"], "failed")
                    self.assertEqual(reftest.compare(row, stream(target))["status"], "passed")
                else:
                    self.assertEqual(row["property"], "lane-position-paint")
                    self.assertEqual(reftest.compare(row, "0 0 100 100 255 0 0")["status"], "failed")
        self.assertEqual(results[position.COLUMN][0]["to"], "height")
        self.assertEqual(results[position.ROW][0]["to"], "grid-row:2/3")
        for name in (position.QUERY, position.MUTATE):
            a, b = results[name]
            self.assertFalse(a["context"]["capture"])
            self.assertTrue(b["context"]["capture"])
            self.assertEqual(a["context"]["query_min"], 100)
            self.assertEqual(b["expected_rectangles"][0][2:4], [100, 200])
            self.assertEqual(a["expected_rectangles"][0][2:4], [200, 200])
            if name == position.MUTATE:
                self.assertEqual(a["children"][1]["height"], 0)
                self.assertEqual(a["context"]["next_child_height"], 200)
                self.assertEqual(b["to"], "query")
        classic, overlay = results[position.SCROLL]
        self.assertEqual(classic["expected_boxes"][0], overlay["expected_boxes"][0])
        self.assertEqual(classic["context"]["width"], 100)
        self.assertEqual(classic["expected_boxes"][1], [3, 3, 83, 87])
        self.assertEqual(overlay["expected_boxes"][1], [3, 3, 100, 100])
        rtl, = results[BASE+"track-reverse-rtl-001.tentative.html"]
        self.assertIn("direction:rtl", rtl["declarations"])
        self.assertIn("track-reverse", rtl["declarations"])
        self.assertEqual(rtl["expected_boxes"][-1], [120, 70, 20, 20])
        nested, = results[position.PREFIX+"column-grid-lanes-out-of-flow-002.html"]
        self.assertEqual(nested["children"][0]["extra_x"], 6)
        self.assertEqual(nested["children"][0]["children"][0]["top"], 30)


if __name__ == "__main__":
    unittest.main()
