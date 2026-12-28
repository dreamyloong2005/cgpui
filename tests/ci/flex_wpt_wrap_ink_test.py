"""Check the paint outside a wrap container as well as its occupied slots."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference, reference_wrap, wrap_ink


class Strokes(unittest.TestCase):
    def test_observed_stroke_not_a_layout_reconstruction(self):
        view = [0, 0, 120, 64]
        raw = "1 B 1 0 0 120 64 0 0 0"
        def render(kind, data=raw):
            return wrap_ink.render(view, data, (None, "1px " + kind + " black"), [])[0]
        self.assertEqual(len({render(k) for k in ("solid", "dotted", "dashed")}), 3)
        for invalid in ("1 R 0 0 120 64 0 0 0", raw.replace("B 1 ", "B 2 "),
                        raw + " extra", "129 " + "B 1 0 0 120 64 0 0 0 " * 129):
            with self.assertRaises(ValueError):
                render("dashed", invalid)


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class WrapInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {n: reference.collect(folder/n, row)[0] for n, row in inventory.inventory(folder, names).items()
                     if reference_wrap.TARGET.fullmatch(n)}

    def test_complete_input_only_wrap_panels(self):
        count = glyphs = 0
        for case in self.cases.values():
            results = protocol.requests(case)
            self.assertEqual(results, protocol.requests(dict(case, tile_controls=[], expected=[])))
            panels = len(case["boxes"])
            self.assertEqual(panels, len(case["tile_controls"]))
            self.assertTrue(all(line.startswith("panel tiles ") for line in results[:panels]))
            count += panels
            glyphs += len(results) - panels
        self.assertEqual((len(self.cases), count, glyphs), (15, 193, 154))

    def test_actual_overflow_and_empty_host(self):
        def single(name, i):
            c = self.cases["flexbox-flex-wrap-vert-" + name + ".html"]
            parts = {k: [c[k][i]] for k in ("identities", "tile_controls", "boxes", "expected")}
            return dict(c, **parts, surface=dict(wrap=True, tiles=[c["surface"]["tiles"][i]]))
        empty = single("002", 0)
        self.assertEqual(evaluate.compare(empty, [("ok", "0 0 14 102|1 B 1 0 0 14 102 0 0 0")])["status"], "passed")
        case = single("001", -1)
        data = ("0 0 14 102 1 1 6 50 7 1 6 150 |5 B 1 0 0 14 102 0 0 0 R 1 1 6 50 173 216 230 "
                "B 1 1 1 6 50 0 0 255 R 7 1 6 150 255 0 255 B 1 7 1 6 150 128 0 128")
        verdict = evaluate.compare(case, [("ok", data)])
        self.assertEqual(verdict["status"], "passed")
        self.assertEqual(verdict["tile_ink"][0]["viewport"], [0, 0, 14, 151])
        for wrong in (data.replace("150 128", "149 128"), data.replace("173 216", "173 217")):
            changed = evaluate.compare(case, [("ok", wrong)])
            self.assertEqual(changed["actual"], verdict["actual"])
            self.assertEqual(changed["status"], "failed")


if __name__ == "__main__":
    unittest.main()
