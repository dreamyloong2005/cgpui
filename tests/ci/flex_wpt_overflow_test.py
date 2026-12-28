"""Pinned overflow references and native transport without control geometry."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, flow_overflow, flow_scroll, geometry_scroll, inventory, protocol
from flex_wpt_support import flow_overflow_auto, flow_overflow_source


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "needs pinned Flexbox sources")
class OverflowControls(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(cls.folder, names)
        cls.checks = {}
        with patch("flex_wpt_support.flow_overflow_controls.defaults", return_value=("serif", 16)), \
             patch("flex_wpt_support.flow_overflow_dynamic.defaults", return_value=("serif", 16)):
            for name, row in cls.rows.items():
                if cases := flow_overflow.collect(cls.folder / name, row):
                    cls.checks[Path(name).stem] = cases

    def test_independent_controls(self):
        self.assertEqual(len(self.checks), 7)
        for seq in self.checks.values():
            for case in seq:
                self.assertNotEqual(case["kind"], "unsupported")
                commands = protocol.requests(case)
                self.assertTrue(commands)
                self.assertEqual(commands, protocol.requests(dict(case, expected=[], reference="")))

    def test_physical_scroll_range_is_signed(self):
        for suffix, origins in (("001", (0, 10)), ("002", (-10, 0))):
            layout, *metrics = self.checks["overflow-area-" + suffix]
            self.assertEqual(len(layout["boxes"]), 17)
            lo, hi = origins
            values = f"80 80 90 90 86 86 {lo} 0 {hi} 10"
            self.assertEqual(geometry_scroll.compare(metrics[1], [values])["status"], "passed")
            wrong = "80 80 90 90 86 86 0 0 0 10"
            self.assertEqual(geometry_scroll.compare(metrics[1], [wrong])["status"], "failed")

    def test_relative_boxes_cannot_inflate_padded_area(self):
        checks = self.checks["overflow-area-003"]
        self.assertEqual(len(checks), 16)
        self.assertEqual(checks[-1]["box"]["children"][0]["relative_left"], -10)
        self.assertEqual(geometry_scroll.compare(checks[-1], ["80 80 80 90 80 80 0 -10 0 0"])["status"], "failed")

    def test_cross_margin_matches_white_control_borders(self):
        case, x, y = self.checks["overflow-top-left"]
        frames = deepcopy(case["expected"])
        self.assertEqual(frames[0][-1], [-202, 44, 500, 30])
        self.assertEqual(frames[1][-1], [6, -202, 30, 500])
        self.assertEqual(flow_scroll.compare(case, frames)["status"], "passed")
        frames[0][-1][0] += 1
        self.assertEqual(flow_scroll.compare(case, frames)["status"], "failed")

    def test_generated_positions_come_from_control_edits(self):
        name = "overflow-auto-005.html"
        test, ref, _ = flow_overflow_source.read(self.folder / name, self.rows[name], False)
        ref.scripts[0] = ref.scripts[0].replace("scrollTop = 1000", "scrollTop = 0")
        original, *metrics = self.checks[Path(name).stem]
        changed = flow_overflow_auto.collect(test, ref)[0]
        self.assertEqual(len(metrics), 12)
        self.assertNotEqual(original["expected"], changed["expected"])
        self.assertEqual(protocol.requests(original), protocol.requests(changed))

    def test_retain_native_tree_and_probe_empty_line(self):
        initial, changed = self.checks["overflow-auto-007"]
        self.assertEqual(changed["before"], initial["box"])
        scroll, probe = protocol.requests(changed)
        self.assertTrue(scroll.startswith("scroll relayout 3 "))
        self.assertTrue(probe.startswith("layout "))
        answers = ["400 100 400 144 400 100", "0 0 0 18"]
        self.assertEqual(geometry_scroll.compare_metrics(changed, answers)["status"], "passed")
        self.assertEqual(geometry_scroll.compare(changed, answers)["status"], "failed")
        answers[0] = "400 100 401 144 400 100"
        self.assertEqual(geometry_scroll.compare_metrics(changed, answers)["status"], "failed")

    def test_non_scrollable_clip_also_checks_the_native_drawing(self):
        layout, paint = self.checks["min-size-auto-overflow-clip"]
        item, = layout["boxes"][0]["children"]
        self.assertTrue(item["clip_overflow"])
        self.assertFalse(item["scrollable_x"])
        self.assertEqual(layout["expected"][0][1], [1, 1, 150, 50])
        self.assertTrue(protocol.requests(paint)[0].startswith("paint "))


if __name__ == "__main__":
    unittest.main()
