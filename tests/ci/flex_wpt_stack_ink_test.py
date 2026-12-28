"""Stack coverage requires both the original commands and their rasterized native ink."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import evaluate, panel_evidence, stack_ink_evidence


def atlas(name):
    return "atlas 1 0 0" + f" G {name} 1 0 0 1 1 0 0 0 ff"*4


def compare(mode, expected, rows):
    names = "xy" if mode == "clip" else "x"
    case = dict(kind="stack", mode=mode, boxes=[{}], expected=expected, computed="ok:ellipsis",
                probes=[dict(text_char_0=ord(t)) for t in names])
    return dict(case, **evaluate.compare(case, [("ok", row) for row in rows]))


class StackInk(unittest.TestCase):
    def test_geometry_does_not_accept_shifted_glyph_or_missing_stream(self):
        fill = dict(width="8px", background="red")
        expected = [dict(style=fill, items=[dict(style=fill, probe=0, label="x")])]
        layout = "8 6 3 - 0 0 8 6 16711680 - 0 0 8 6 16711680 x 0 0 8 6 0"
        ink = "3 R 0 0 8 6 255 0 0 R 0 0 8 6 255 0 0 G 78 1 0 0 1 1 0 0 0 ff"
        def test(raw):
            return compare("labels", expected, [raw, "0 0 8 6", atlas("78")])
        good = test(layout + "|" + ink)
        self.assertEqual(good["status"], "passed")
        bad = test(layout + "|" + ink.replace("78 1 0", "78 1 1"))
        self.assertEqual(bad["actual"], good["actual"])
        self.assertEqual(bad["status"], "failed")
        self.assertEqual(test(layout.replace("x 0", "x 1") + "|" + ink)["status"], "failed")
        with self.assertRaises(ValueError):
            test(layout)

    def test_bordered_list_requires_black_edge_and_visible_word(self):
        expected = dict(width=8, fill=255, border=0, inline=True, items=[
            dict(border=1, margin=0, fill=0xff0000, text="x")])
        layout = "8 8 3 - 0 0 8 8 255 #1 0 0 8 8 16711680 x 1 1 6 6 0"
        ink = ("4 R 0 0 8 8 0 0 255 R 0 0 8 8 255 0 0 B 1 0 0 8 8 0 0 0 G 78 1 1 1 1 1 0 0 0 ff")
        def test(data):
            return compare("list", expected, [layout+"|"+data, "0 0 6 6", atlas("78")])
        self.assertEqual(test(ink)["status"], "passed")
        self.assertEqual(test(ink.replace("0 0 0 G", "0 255 0 G"))["status"], "failed")
        with self.assertRaises(ValueError):
            test(ink.split(" B ")[0])

    def test_scissor_and_hidden_word_have_independent_evidence(self):
        plan = [dict(width=4, items=[dict(text=t, weight=400, probe=i) for i, t in enumerate("xy")])]
        layout = "4 6 2 x 0 0 8 6 0 0 0 4 6 400 y 8 0 8 6 0 0 0 4 6 400"
        ink = "2 C 0 0 4 6 G 78 1 0 0 1 1 0 0 0 ff C 0 0 4 6 G 79 1 8 0 1 1 0 0 0 ff"
        def test(data):
            return compare("clip", plan, [layout+"|"+data, "0 0 8 6", "0 0 8 6", atlas("78"), atlas("79"),
                                          "ok:ellipsis"])
        good = test(ink)
        self.assertEqual(good["status"], "passed")
        self.assertEqual(good["stack_ink"][0]["glyph_runs"], ["x"])
        self.assertTrue(stack_ink_evidence.complete(good, True, panel_evidence.digest_pair))
        for key in ("unclipped", "scissors", "control_scissors"):
            missing = deepcopy(good)
            del missing["stack_ink"][0][key]
            self.assertFalse(stack_ink_evidence.complete(missing, True, panel_evidence.digest_pair))
        bad = test(ink.replace("79 1 8", "79 1 9"))
        self.assertEqual(bad["status"], "failed")
        self.assertFalse(bad["stack_ink"][0]["unclipped"]["match"])
        self.assertEqual(test(ink.replace("4 6 G", "5 6 G"))["status"], "failed")


if __name__ == "__main__":
    unittest.main()
