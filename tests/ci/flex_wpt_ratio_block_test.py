"""Independent fixed-width controls for ratio-derived max-content contributions."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, flows, flow_ratio, inventory, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "needs pinned Flexbox sources")
class RatioBlocks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        cls.checks = flows.collect(folder / flow_ratio.NAME, rows[flow_ratio.NAME])

    def test_reference_widths_are_not_inputs(self):
        self.assertEqual(len(self.checks), 14)
        for case in self.checks:
            self.assertEqual(case["kind"], "flows")
            self.assertEqual(protocol.requests(case), protocol.requests(dict(case, expected=[], reference="")))
            box = case["boxes"][0]
            while "ratio" not in box:
                box = box["children"][0]
            self.assertNotIn("width", box)

    def test_max_content_parent_and_min_content_floor(self):
        self.assertTrue(self.checks[2]["boxes"][0]["children"][0]["width_max_content"])
        self.assertEqual(self.checks[2]["expected"][1], [0, 0, 20, 20])
        for i in (9, 10, 13):
            case = self.checks[i]
            frames = deepcopy(case["expected"])
            self.assertEqual(frames[-1][2], 30)
            self.assertEqual(flows.compare(case, [frames])["status"], "passed")
            frames[-1][2] = 20
            self.assertEqual(flows.compare(case, [frames])["status"], "failed")

    def test_neighbor_uses_standalone_typography(self):
        case = self.checks[8]
        self.assertTrue(case["boxes"][1]["measure_text"])
        frames = case["expected"] + [[20, 0, 48, 20]]
        self.assertEqual(flows.compare(case, [frames, [[0, 0, 48, 20]]])["status"], "passed")
        frames[-1][0] = 90
        self.assertEqual(flows.compare(case, [frames, [[0, 0, 48, 20]]])["status"], "failed")


if __name__ == "__main__":
    unittest.main()
