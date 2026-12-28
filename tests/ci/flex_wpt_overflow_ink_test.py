"""Observe overflow paints in addition to signed CSSOM and physical box assertions."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, flow_overflow, inventory, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class OverflowInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        with patch("flex_wpt_support.flow_overflow_controls.defaults", return_value=("serif", 16)):
            for name, row in inventory.inventory(folder, names).items():
                if not flow_overflow._TARGET.fullmatch(name) or name.endswith(("003.html", "007.html")):
                    continue
                case, *_ = flow_overflow.collect(folder / name, row)
                cls.cases[Path(name).stem] = case

    def test_independent_controls(self):
        self.assertEqual(len(self.cases), 5)
        self.assertEqual(sum(len(c["overflow_controls"]) for c in self.cases.values()), 49)
        for c in self.cases.values():
            self.assertEqual(protocol.requests(c), protocol.requests(dict(c, expected=[], overflow_controls=[])))

    def test_rtl_vertical_and_horizontal_word_probes(self):
        queries = protocol.requests(self.cases["overflow-top-left"])
        self.assertEqual(sum(q.startswith("panel glyph ") for q in queries), 4)

    def test_one_radial_pixel_cannot_hide_behind_identical_bounds(self):
        from flex_wpt_support.overflow_ink_radial import _reference
        case = deepcopy(self.cases["overflow-auto-005"])
        for key in ("boxes", "expected", "overflow_controls"):
            case[key] = case[key][:1]
        case["surface"]["overflow"] = case["surface"]["overflow"][:1]
        view, child = case["expected"][0]
        gradient = case["overflow_controls"][0]["items"][1]["radial"]
        pixels = _reference(view, child, gradient)
        raw = "0 0 0 100 100 0 0 200 200 |100 100 1 0 0 200 200 16711680 1 0 0 100 100|radial "
        good = evaluate.compare(case, [("ok", raw + pixels.hex())])
        self.assertEqual(good["status"], "passed")
        bad = evaluate.compare(case, [("ok", raw + bytes([pixels[0] ^ 1]).hex() + pixels[1:].hex())])
        self.assertEqual(bad["status"], "failed")
        self.assertEqual(bad["overflow_ink"][0]["differing_pixels"], 1)
        with self.assertRaises(ValueError):
            evaluate.compare(case, [("ok", raw.replace("1 0 0 100 100|", "1 0 0 100 99|") + pixels.hex())])

    def test_signed_scroll_origins_change_the_visible_gradient(self):
        from flex_wpt_support.overflow_ink_radial import _reference
        case = self.cases["overflow-auto-005"]
        crops = {_reference(view, child, plan["items"][1]["radial"])
                 for (view, child), plan in zip(case["expected"], case["overflow_controls"], strict=True)}
        self.assertEqual(len(crops), 4)

    def test_visible_padded_box_not_transparent_edge_color(self):
        case = deepcopy(self.cases["overflow-area-001"])
        for key in ("boxes", "expected", "overflow_controls"):
            case[key] = case[key][1:2]
        case["surface"]["overflow"] = case["surface"]["overflow"][1:2]
        raw = "0 0 0 86 86 33 33 30 30 |86 86 2 0 0 86 86 B 3 255 65535 0 33 33 30 30 32896 1 3 3 80 80"
        pair = evaluate.compare(case, [("ok", raw)])
        self.assertEqual(pair["status"], "passed")
        self.assertTrue(pair["overflow_ink"][0]["match"])
        case["overflow_controls"][0]["items"][1]["fill"] = 0xff0000
        mismatch = evaluate.compare(case, [("ok", raw)])
        self.assertEqual(mismatch["actual"], case["expected"])
        self.assertEqual(mismatch["status"], "failed")


if __name__ == "__main__":
    unittest.main()
