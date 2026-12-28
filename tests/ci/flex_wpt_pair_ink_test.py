"""Separate live paint evidence for a retained page and a fresh control."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import evaluate, flow_pair_boxes, protocol, visual_pixels


def paired(boxes, layers, before=None):
    data = dict(kind="flows", comparison="paired-native-boxes-and-ink",
                boxes=boxes+deepcopy(boxes), layers=layers, expected=deepcopy(layers),
                surface=dict(paired=deepcopy(layers)))
    if before:
        data.update(before=before)
    return data


class PairInk(unittest.TestCase):
    def setUp(self):
        box = dict(width=20, height=10)
        self.case = paired([box], [dict(ink=[dict(fill=32768, edges={}, parent=-1)], gap=0)],
                           before=[dict(box, width=100)])
        self.strip = "0 0 20 10|20 10 1 0 0 20 10 32768 0"

    def test_live_subject_changes_do_not_affect_the_fresh_control(self):
        test, ref = protocol.requests(self.case)
        self.assertTrue(test.startswith("paint observed relayout 1 "))
        self.assertTrue(ref.startswith("paint observed ") and "relayout" not in ref)
        self.assertEqual(protocol.requests(dict(self.case, expected=[])), [test, ref])
        self.case["surface"]["paired"][0]["ink"][0]["fill"] = 255
        changed, control = protocol.requests(self.case)
        self.assertEqual(changed, test)
        self.assertNotEqual(control, ref)

    def test_both_surfaces_and_the_live_layout_are_gates(self):
        original = [("ok", "1 "+self.strip), ("ok", "0 "+self.strip)]
        self.assertTrue(evaluate.compare(self.case, original)["pair_ink"]["match"])
        bad = evaluate.compare(self.case, [("ok", "1 "+self.strip.replace("1 0 0 20", "1 1 0 20")), original[1]])
        self.assertEqual((bad["status"], bad["differing_pixels"]), ("failed", 0))
        self.assertFalse(bad["pair_ink"]["match"])
        with self.assertRaises(ValueError):
            evaluate.compare(self.case, [original[1], original[1]])
        with self.assertRaises(ValueError):
            evaluate.compare(self.case, [original[0], original[0]])
        self.case["expected"][0]["ink"][0].update(fill=255)
        different = evaluate.compare(self.case, original)
        self.assertTrue(different["pair_ink"]["match"])
        self.assertEqual((different["status"], different["differing_pixels"]), ("failed", 200))

    def test_ahem_clip_is_authored_on_the_word(self):
        leaf = dict(tag="div", text="YY", parent=0, attrs={})
        doc = dict(start=0, nodes=[dict(tag="div", text="", parent=-1, attrs={}), leaf])
        styles = [dict(display="flex"), {"font-family": "Ahem", "font-size": "10px",
                                       "overflow-x": "hidden", "overflow-y": "hidden"}]
        case = paired(*flow_pair_boxes.build(doc, styles))
        self.assertIn("clip_word 1", protocol.requests(case)[0])
        word = "0 0 0 20 9 0 0 20 9 |20 9 1 0 0 20 10 0 "
        clipped = ("ok", word+"1 0 0 20 9")
        self.assertEqual(evaluate.compare(case, [clipped, clipped])["status"], "passed")
        self.assertEqual(evaluate.compare(case, [clipped, ("ok", word+"0")])["status"], "failed")

    def test_real_label_coverage_not_the_label_rectangle(self):
        leaf = dict(tag="div", text="A", parent=0, attrs={}, default_family="Example")
        doc = dict(start=0, nodes=[dict(tag="div", text="", parent=-1, attrs={}), leaf])
        case = paired(*flow_pair_boxes.build(doc, [dict(display="flex"), {}]))
        self.assertTrue(protocol.requests(case)[0].startswith("panel paired "))
        glyph = "0 0 0 20 10 0 0 20 10 |1 G 41 1 0 0 1 1 0 0 0 ff"
        a = ("ok", glyph)
        self.assertEqual(evaluate.compare(case, [a, a])["status"], "passed")
        different = evaluate.compare(case, [a, ("ok", glyph[:-2] + "80")])
        self.assertEqual((different["status"], different["differing_pixels"]), ("failed", 0))
        self.assertFalse(different["pair_ink"]["match"])
        with self.assertRaises(ValueError):
            evaluate.compare(case, [a, ("ok", glyph.replace("G 41", "G 42"))])
        with self.assertRaises(ValueError):
            evaluate.compare(case, [a, ("ok", glyph.replace("0 0 0 20", "1 0 0 20"))])
        case["layers"][0]["ink"][0]["fill"] = 0
        with self.assertRaises(ValueError):
            evaluate.compare(case, [a, a])

    def test_only_explicit_one_to_one_space_has_an_empty_atlas_pixel(self):
        area = [0, 0, 24, 12]
        stream = "1 G 412042 3 0 1 1 1 0 0 0 ff 1 1 1 1 0 0 0 00 2 1 1 1 0 0 0 aa"
        with self.assertRaises(ValueError):
            visual_pixels.render(area, stream)
        self.assertEqual(visual_pixels.render(area, stream, text_spaces=True)[1]["glyph_runs"], ["A B"])
        for bad in (stream.replace("412042", "414142"), stream.replace("412042", "41204242"),
                    stream.replace("ff", "00"), stream.replace("1 1 1 1 0 0 0 00", "1 1 2 1 0 0 0 0000")):
            with self.assertRaises(ValueError):
                visual_pixels.render(area, bad, text_spaces=True)


if __name__ == "__main__":
    unittest.main()
