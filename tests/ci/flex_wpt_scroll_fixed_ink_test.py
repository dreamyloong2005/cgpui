"""Paint the fixed scroll fixtures without consulting the reference at request time."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, inventory, flow_scroll, protocol, evaluate


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "needs pinned Flexbox sources")
class ScrollPaint(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        for name, row in inventory.inventory(folder, names).items():
            cases = flow_scroll.collect(folder / name, row)
            if cases and cases[0].get("comparison") == "scroll-strips":
                cls.cross = cases[0]
            if cases and cases[0].get("comparison") == "scroll-reveal":
                cls.reveal = cases[0]
            if cases and cases[0].get("comparison") == "scroll-fixed-controls":
                cls.cases[name] = cases[0]

    def test_cross_axis_pseudo_is_a_real_negative_layer_not_a_control_color(self):
        lines = protocol.requests(self.cross)
        self.assertEqual(len(lines), 8)
        for line in lines:
            self.assertIn("absolute 1", line)
            self.assertIn("16711680 -1 1 0", line)
        copy = deepcopy(self.cross)
        del copy["expected"], copy["scroll_fixed_controls"]
        self.assertEqual(protocol.requests(copy), lines)

    def test_scroll_ink_requires_both_observations_and_viewport(self):
        from flex_wpt_support.panel_evidence import panel_method
        case = self.cases["layout-algorithm_algo-cross-line-001.html"]
        rect = [0, 0, 200, 200, 32768]
        pair = dict(actual_sha256="0"*64, control_sha256="0"*64, match=True, differing_pixels=0,
                    rectangles=[rect], control_rectangles=[rect], viewport=rect[:4], relayout_steps=0)
        self.assertEqual(panel_method(dict(case, scroll_fixed_ink=[pair]), True), "native-panel")
        for key in ("rectangles", "control_rectangles", "viewport", "differing_pixels"):
            change = dict(case, scroll_fixed_ink=[dict(pair, **{key: None})])
            self.assertEqual(panel_method(change, True), "non-pixel")

    def test_reveal_must_relayout_and_clip_the_new_positioned_child(self):
        query, = protocol.requests(self.reveal)
        self.assertTrue(query.startswith("paint observed relayout 1 "))
        layout = "1 0 0 784 0 0 0 0 0 0 0 0 0 0 0 100 100 0 0 100 200|"
        raw = layout + "784 0 1 0 0 100 200 32768 1 0 0 100 100"
        ok = evaluate.compare(self.reveal, [("ok", raw)])
        self.assertEqual(ok["status"], "passed")
        with self.assertRaises(ValueError):
            evaluate.compare(self.reveal, [("ok", "0" + raw[1:])])
        bad = evaluate.compare(self.reveal, [("ok", raw[:-3] + "101")])
        self.assertEqual(bad["actual"], ok["actual"])
        self.assertEqual(bad["status"], "failed")
        self.assertEqual(bad["scroll_fixed_ink"][0]["differing_pixels"], 100)

    def test_native_input_uses_only_authored_tree_and_brushes(self):
        solid = [v for k, v in self.cases.items() if k != "percentage-heights-004.html"]
        self.assertEqual(len(solid), 9)
        self.assertEqual(sum(len(c["boxes"]) for c in solid), 35)
        for case in solid:
            lines = protocol.requests(case)
            self.assertTrue(all(q.startswith("paint observed ") for q in lines))
            change = deepcopy(case)
            del change["expected"], change["scroll_fixed_controls"]
            self.assertEqual(lines, protocol.requests(change))

    def test_opaque_siblings_cover_red_only_when_both_were_drawn_in_order(self):
        case = self.cases["layout-algorithm_algo-cross-line-001.html"]
        layout = "0 0 0 200 200 0 0 100 200 100 0 100 200|200 200 3 "
        red = "0 0 200 200 16711680 0 "
        both = "0 0 100 200 32768 0 100 0 100 200 32768 0 "
        ok = evaluate.compare(case, [("ok", layout + red + both)])
        self.assertEqual(ok["status"], "passed")
        bad = evaluate.compare(case, [("ok", layout + both + red)])
        self.assertEqual(bad["status"], "failed")
        self.assertEqual(bad["actual"], ok["actual"])
        self.assertEqual(bad["scroll_fixed_ink"][0]["differing_pixels"], 40000)


if __name__ == "__main__":
    unittest.main()
