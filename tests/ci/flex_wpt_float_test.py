"""Independent BFC controls, inert blanks and painted floated flex items."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, flows, inventory, protocol, flow_float


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "needs pinned Flexbox sources")
class FloatControls(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        with patch.object(flow_float, "defaults", return_value=("serif", 16)):
            for name, row in inventory.inventory(folder, names).items():
                if flow_float.TARGET.fullmatch(name):
                    case, = flows.collect(folder / name, row, object())
                    cls.cases[Path(name).stem] = case

    def test_controls_are_not_native_inputs(self):
        self.assertEqual(len(self.cases), 8)
        for case in self.cases.values():
            self.assertNotEqual(case["kind"], "unsupported")
            lines = protocol.requests(case)
            self.assertTrue(lines)
            self.assertEqual(lines, protocol.requests(dict(case, expected={}, reference="")))

    def check_frames(self, name, frames):
        case = self.cases["flexbox_" + name]
        result = [frames, [[0, 0, 40, 20]], [[0, 0, 240, 20]]]
        self.assertEqual(flows.compare(case, result)["status"], "passed")
        bad = deepcopy(result)
        bad[0][2][0] += 1
        self.assertEqual(flows.compare(case, bad)["status"], "failed")
        return case["boxes"][0]["children"][1]

    def test_clear_applies_to_host_not_item(self):
        floating = [0, 0, 72, 52]
        a = self.check_frames("box-clear", [[0, 0, 784, 180], floating, [0, 52, 784, 128], [32, 84, 240, 64]])
        b = self.check_frames("item-clear", [[0, 0, 784, 128], floating, [72, 0, 712, 128], [104, 32, 240, 64]])
        self.assertTrue(a["clear_both"])
        self.assertFalse(b["clear_both"])
        self.assertTrue(b["children"][0]["clear_both"])

    def test_percentage_that_cannot_fit_beside_float(self):
        box = self.check_frames("fbfc", [[0, 0, 600, 148], [0, 0, 150, 20], [0, 20, 480, 128], [32, 52, 240, 64]])
        self.assertEqual(box["width_percent"], 80)
        self.assertFalse(box["clear_both"])

    def test_negative_margin_does_not_cover_float(self):
        a = self.check_frames("fbfc2", [[0, 0, 800, 84], [0, 0, 200, 20], [200, 0, 400, 84], [232, 32, 240, 20]])
        b = self.check_frames("flex-formatting-interop",
                              [[0, 0, 800, 56], [0, 0, 200, 20], [200, 0, 200, 56], [232, 0, 244, 24]])
        self.assertEqual(a["margin_left"], -200)
        self.assertIn("flex:none", b["children"][0]["style"])

    def test_negative_margin_hides_text_and_background(self):
        for name, width in (("block", 784), ("inline-float", 40)):
            case = self.cases["flexbox_" + name]
            run = [0, -320, 40, 20]
            results = [[[0, 0, 784, 0], [0, -320, width, 20], run], [[0, 0, 40, 20]]]
            self.assertEqual(flows.compare(case, results)["status"], "passed")
            run[1] = 0
            self.assertEqual(flows.compare(case, results)["status"], "failed")

    def test_negative_z_failure_flag_is_not_discarded(self):
        case = self.cases["flexible-box-float"]
        self.assertEqual(case["kind"], "paint")
        self.assertTrue(case["boxes"][0]["children"][0]["float_right"])
        self.assertEqual(case["layers"][0]["ink"][-1]["z"], -1)
        self.assertEqual(case["expected"][0], [0, 0, 600, 30, 0xff0000])


if __name__ == "__main__":
    unittest.main()
