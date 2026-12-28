"""Cyclic percentages, intrinsic sizes and forced versus overlay scrollbars."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, flow_percent, flow_scroll, geometry_scroll, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "needs pinned Flexbox sources")
class PercentControls(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(folder, names)
        cls.subjects = {name: flow_scroll.collect(folder / name, cls.rows[name]) for name in flow_percent.NAMES}

    def test_all_panels_and_query_separation(self):
        self.assertEqual(len(self.subjects), 6)
        self.assertEqual(sum(map(len, self.subjects.values())), 28)
        for cases in self.subjects.values():
            self.assertEqual(cases[0]["kind"], "flows")
            for case in cases:
                self.assertEqual(protocol.requests(case), protocol.requests(dict(case, expected=None)))
            for metric in cases[1:]:
                self.assertEqual(metric["kind"], "scroll")

    def test_scrollable_percentage_does_not_create_vertical_overflow(self):
        case, *checks = self.subjects["percentage-heights-004.html"]
        frames = case["expected"]
        self.assertEqual([r[-1][3] for r in frames], [160, 160, 145, 145])
        self.assertEqual(case["boxes"][3]["children"][0]["children"][0]["height_percent"], 100)
        self.assertEqual(geometry_scroll.compare(checks[-1], ["200 145 200 145 200 160"])["status"], "passed")
        self.assertEqual(geometry_scroll.compare(checks[-1], ["200 145 200 160 200 160"])["status"], "failed")

    def test_indefinite_main_does_not_resolve_to_half_the_clamped_size(self):
        case, *checks = self.subjects["percentage-heights-015.html"]
        self.assertEqual(case["boxes"][0]["children"][0]["children"][0]["height_percent"], 50)
        self.assertTrue(all(f[-2][3] == 250 and f[1][3] == 200 for f in case["expected"]))
        self.assertEqual(case["expected"][6][-1][2], 85)
        self.assertEqual(geometry_scroll.compare(checks[6], ["85 185 85 250 100 200"])["status"], "passed")

    def test_definite_stretch_and_auto_height_include_different_gutter_spaces(self):
        case, *_ = self.subjects["flexbox-definite-sizes-005.html"]
        self.assertEqual(len(case["boxes"]), 8)
        self.assertEqual(case["expected"][-1][-1], [0, 0, 769, 45])
        case, *_ = self.subjects["auto-height-column-with-border-and-padding.html"]
        self.assertEqual(case["expected"][1][0], [0, 0, 784, 85])
        self.assertEqual(case["expected"][1][-1], [10, 10, 749, 0])

    def test_cyclic_padding_floor_does_not_feed_back_to_outer_width(self):
        case, = self.subjects["percentage-padding-002.html"]
        box, = case["boxes"]
        inner, = box["children"]
        self.assertEqual(inner["padding_percent_left"], 100)
        self.assertNotIn("width", box)
        frames = deepcopy(case["expected"])
        self.assertEqual(frames[0], [[0, 0, 20, 40], [5, 5, 30, 30]])
        self.assertEqual(flow_scroll.compare(case, frames)["status"], "passed")
        frames[0][1][2] = 10
        self.assertEqual(flow_scroll.compare(case, frames)["status"], "failed")

    def test_fixed_shrink_to_fit_uses_the_widest_label_on_every_line(self):
        case, = self.subjects["position-fixed-001.html"]
        box, *probes = case["boxes"]
        self.assertTrue(box["shrink_to_fit"] and box["fixed"])
        self.assertTrue(all(p["measure_text"] for p in probes))
        actual = [[[0, 0, 300, 36], [0, 0, 300, 18], [0, 0, 300, 18],
                   [0, 18, 300, 18], [0, 18, 300, 18]], [[0, 0, 300, 18]], [[0, 0, 40, 18]]]
        self.assertEqual(flow_scroll.compare(case, actual)["status"], "passed")
        actual[0][-1][2] = 40
        self.assertEqual(flow_scroll.compare(case, actual)["status"], "failed")
