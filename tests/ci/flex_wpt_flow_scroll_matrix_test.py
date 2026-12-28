"""Reverse-panel controls, logical axes and real scroll range assertions."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, flow_scroll, flow_scroll_source, flow_scroll_script, geometry_scroll


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "needs pinned Flexbox sources")
class ScrollMatrix(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(cls.folder, names)

    def test_matrix_registers_24_panels_and_scroll_ranges_per_source(self):
        for name in ("scrollbars.html", "scrollbars-auto.html", "scrollbars-no-margin.html"):
            case, *checks = flow_scroll.collect(self.folder / name, self.rows[name])
            self.assertEqual(len(checks), 24)
            self.assertEqual(len(case["boxes"]), 24)
            self.assertEqual(len(case["expected"]), 24)
            self.assertEqual(case["expected"][0][0][2], 104)
            side = 34 if "no-margin" in name else 40
            self.assertEqual(case["expected"][0][0][3], side + 4)
            expected = f"100 {side} {3*side} {side} 104 {side+4}"
            self.assertEqual(geometry_scroll.compare(checks[0], [expected])["status"], "passed")
            altered = expected.replace(str(3*side), str(3*side - 1))
            self.assertEqual(geometry_scroll.compare(checks[0], [altered])["status"], "failed")

    def test_reverse_is_not_the_forward_placement(self):
        name = "scrollbars.html"
        case = flow_scroll.collect(self.folder / name, self.rows[name])[0]
        self.assertEqual(case["expected"][0][1], [5, 5, 34, 34])
        self.assertEqual(case["expected"][6][1], [65, 5, 34, 34])
        self.assertEqual(case["expected"][9][1], [5, 5, 34, 34])
        self.assertEqual(case["expected"][18][1], [5, 65, 34, 34])

    def test_wrong_number_or_missing_centered_label_fails(self):
        name = "scrollbars-auto.html"
        case = flow_scroll.collect(self.folder / name, self.rows[name])[0]
        frames = []
        for root, *items in case["expected"]:
            records = [root]
            for item in items:
                x, y, w, h = item
                records.extend([item, [x + 7, y + 7, w - 14, h - 14]])
            frames.append(records)
        self.assertEqual(flow_scroll.compare(case, frames)["status"], "passed")
        frames[8][2][0] += 1
        self.assertEqual(flow_scroll.compare(case, frames)["status"], "failed")

    def test_inert_program_cannot_accept_extra_script(self):
        name = "scrollbars.html"
        test, ref, _ = flow_scroll_source.read(self.folder / name, self.rows[name])
        for side in ("source", "reference"):
            a, b = deepcopy(test), deepcopy(ref)
            (a if side == "source" else b).scripts[0] += "\nextra();"
            with self.assertRaises(ValueError):
                list(flow_scroll_script.expand(a, b))


if __name__ == "__main__":
    unittest.main()
