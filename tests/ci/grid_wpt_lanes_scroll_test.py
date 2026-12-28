"""Nested Grid Lanes scrolling: native-only geometry and pinned JS assertions."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, evaluate, lanes_scroll, programs, protocol
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
NAMES = list(lanes_scroll.DIGESTS)


class ScrollTransportTest(unittest.TestCase):
    def test_untrusted_fixtures_cannot_reach_script_host(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / NAMES[0]
            path.parent.mkdir(parents=True)
            path.write_text("<script>alert(1)</script>")
            with self.assertRaisesRegex(ValueError, "unreviewed"):
                programs.extract(path, NAMES[0], dict(type="testharness"))

    def test_valid_geometry_alone_cannot_pass_without_the_oracle(self):
        row = dict(kind="relayout", property="lane-scroll", phases=2, expected=[],
                   to="width:42\x1ereset\x1ewidth:0")
        value = "0 42 70 70 50 20 5 140 80 1 0 70 70 70 40 10 80 80"
        result = evaluate.compare(row, ("ok", value), [])
        self.assertEqual(result["status"], "not-run")
        self.assertEqual(len(result["actual"]), 2)
        missing = dict(row, **result)
        lanes_scroll.verify(GRID, [missing], None)
        self.assertEqual(missing["status"], "unsupported")
        for invalid in (value[:10], value + " 1", value.replace("42", "0"), value.replace("50", "71"),
                        value.replace("1 0", "0 0"), value.replace("42", "nan"), value.replace("140", "70")):
            with self.subTest(trace=invalid):
                self.assertEqual(evaluate.compare(row, ("ok", invalid), [])["status"], "failed")
        failed = dict(row, status="failed", error="native error")
        lanes_scroll.verify(GRID, [failed], None)
        self.assertEqual(failed["status"], "failed")

    def test_scroll_decision_depends_on_actual_native_overflow(self):
        folder = ROOT / "tests/ui"
        tree = (folder / "grid_wpt_lane_scroll_tree.hpp").read_text(encoding="utf8")
        host = (folder / "grid_wpt_lane_scroll.hpp").read_text(encoding="utf8")
        self.assertIn("layout_inherited_grid_lanes", tree)
        self.assertIn("grid_lane_scroll_size", host)
        self.assertIn("scroll.width > client_width", host)
        self.assertIn("target.set_inline_style", host)
        self.assertIn("tree.reset(r)", host)
        self.assertNotIn("expectedHeight", host + tree)
        self.assertNotIn("grid_lane_scroll_size", (folder / "grid_wpt_relayout.hpp").read_text(encoding="utf8"))


@unittest.skipUnless((GRID / NAMES[0]).exists(), "pinned WPT cache not populated")
class ScrollProgramsTest(unittest.TestCase):
    def test_script_oracle_values_do_not_enter_the_request(self):
        for n, name in enumerate(NAMES):
            row, = programs.extract(GRID / name, name, dict(type="testharness"))
            self.assertEqual(row["phases"], 6 if n == 0 else 3)
            self.assertEqual(row["to"].split("\x1e").count("reset"), 1 if n == 0 else 0)
            self.assertEqual(row["context"]["scrollbar_height"], 16)
            self.assertEqual(row["expected"], [])
            outer, middle, inner, leaf, marker, overflow = protocol.flatten(row["children"])
            self.assertEqual([node["child_count"] for node in (outer, middle, inner)], [1, 1, 3])
            self.assertEqual((middle["width"], marker["width"], overflow["height"]), (80, 10, 0))
            self.assertTrue(middle["scrollable_x"])
            self.assertIn("aspect-ratio:1 / 4", leaf["declarations"])
            if n:
                self.assertIn("row-gap:25%", middle["template"])
            else:
                self.assertEqual((middle["padding_top"], middle["border_top"]), (5, 3))
            line, code = lanes_scroll._script(GRID / name, name)
            changed = code.replace("[210, 16]", "[210, 73]").replace("expectedHeight / 4", "expectedHeight / 7")
            with patch.object(lanes_scroll, "_script", return_value=(line, changed)):
                other, = lanes_scroll.cases(GRID / name, name)
            self.assertEqual(protocol.request(0, row), protocol.request(0, other))
            self.assertNotEqual(lanes_scroll._writes(code), lanes_scroll._writes(code.replace("[210,", "[90,")))

    @unittest.skipUnless(cascade.browser_path(), "Chromium needed for WPT replay")
    def test_bad_native_geometry_fails_all_affected_assertions_not_just_the_first(self):
        rows = []
        for name in NAMES:
            row, = lanes_scroll.cases(GRID / name, name)
            trace = []
            reset = False
            for op in row["to"].split("\x1e"):
                if op == "reset":
                    reset = True
                    continue
                trace.append(f"{int(reset)} {op.split(':')[1]} 999 999 999 999 999 999 999")
                reset = False
            rows.append(dict(row, file=name, **lanes_scroll.trace(row, " ".join(trace))))
        lanes_scroll.verify(GRID, rows, cascade.browser_path())
        self.assertEqual([c["status"] for c in rows], ["failed", "failed"])
        self.assertEqual([c["scrollbar_assertions"] for c in rows], [24, 12])
        for c in rows:
            self.assertGreater(len(c["scrollbar_failures"]), 1)
            self.assertEqual(c["scrollbar_failures"][-1][0], c["scrollbar_assertions"] - 1)


if __name__ == "__main__":
    unittest.main()
