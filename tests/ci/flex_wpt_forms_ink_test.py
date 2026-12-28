"""Inspect real form commands independently of their intrinsic geometry verdicts."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, flow_forms, inventory, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox source")
class FormsInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        for name, row in inventory.inventory(folder, names).items():
            if cases := flow_forms.collect(folder / name, row):
                cls.cases[Path(name).stem] = cases[0]

    def test_appearance_does_not_substitute_reference_layout(self):
        self.assertEqual(len(self.cases), 10)
        for case in self.cases.values():
            queries = protocol.requests(case)
            self.assertTrue(queries[0].startswith(("panel forms ", "paint observed ")))
            self.assertEqual(queries, protocol.requests(dict(case, expected=[], control=[], actual=[])))
            self.assertNotIn("form_skin", repr(case["boxes"]))
        case = deepcopy(self.cases["select-element-zero-height-002"])
        query = protocol.requests(case)
        case["forms_controls"][0]["items"][1]["fill"] = 0xff0000
        test, ref = protocol.requests(case)
        self.assertEqual(test, query[0])
        self.assertNotEqual(ref, query[1])

    def test_native_toggle_requires_both_strokes(self):
        case = self.cases["stretch-flex-item-radio-input"]
        stroke = "|radio 0 0 50 50 25 1 123456 56789"
        test = "0 0 50 50 0 0 50 50" + stroke
        control = "0 0 50 50" + stroke
        def observe(head):
            return evaluate.compare(case, [("ok", row) for row in (head, test, control, control)])
        self.assertEqual(observe(test)["status"], "passed")
        self.assertEqual(observe(test.replace("56789", "56788"))["status"], "failed")
        for bad in (test.replace("radio", "checkbox"), test.removesuffix(stroke) + "|0", test + " 1"):
            with self.assertRaises(ValueError):
                observe(bad)

    def test_overflow_target_does_not_depend_on_native_scroll_clip(self):
        case = self.cases["fieldset-as-item-overflow"]
        prefix = ("0 0 0 106 106 3 3 100 100 3 3 100 200|106 106 2 "
                  "0 0 106 106 B 3 0 -1 0 3 3 100 200 32768 ")
        def inspect(clip):
            return evaluate.compare(case, [("ok", prefix + clip)])
        self.assertEqual(inspect("1 3 3 100 100")["status"], "passed")
        self.assertEqual(inspect("0")["status"], "failed")

    def test_slider_rejects_a_missing_thumb_on_both_sides(self):
        case = self.cases["flexitem-stretch-range"]
        host = "0 0 784 200 "
        track = "0 98 784 4"
        thumb = "388 0 8 200"
        base = f"{host}{host}| range;"
        fills = f"R {track} 120 128 140 R 0 98 392 4 46 116 255"
        def observe(commands):
            data = [("ok", base + commands), ("ok", host + thumb), ("ok", host + track)]
            return evaluate.compare(case, data*2)
        self.assertEqual(observe(f"3 {fills} R {thumb} 245 247 250")["status"], "passed")
        for mismatch in (f"2 {fills}", f"3 {fills} R 389 0 8 200 245 247 250"):
            with self.assertRaises(ValueError):
                observe(mismatch)


if __name__ == "__main__":
    unittest.main()
