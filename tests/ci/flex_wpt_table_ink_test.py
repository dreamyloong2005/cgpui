"""Retained table drawing and an independently measured fresh control."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import protocol, evaluate


def table():
    root = dict(width=20, height=8, style="display:flex", children=[dict(table_role=1, width=20, height=8)])
    layer = dict(ink=[dict(parent=-1, fill=None, edges={}), dict(parent=0, fill=32768, edges={})], gap=0)
    return dict(kind="flows", comparison="table-control-rgb", boxes=[root, deepcopy(root)],
                layers=[layer], surface=dict(table=[deepcopy(layer)], caption=False), expected=[deepcopy(layer)])


class TableInk(unittest.TestCase):
    def setUp(self):
        self.case = table()
        self.raw = "0 0 0 20 8 0 0 20 8|1;R 0 0 20 8 32768 0 -1 1|"
        self.answer = ("ok", self.raw)

    def test_control_independent_and_fresh(self):
        self.case.update(before=[dict(self.case["boxes"][0], width=10)])
        a, b = protocol.requests(self.case)
        self.assertIn("panel table 1 0 0 relayout 1 ", a)
        self.assertIn("table_role 1", a)
        self.assertNotIn("relayout", b)
        self.assertEqual(protocol.requests(dict(self.case, expected=[])), [a, b])
        self.case["surface"]["table"][0]["ink"][1]["fill"] = 0
        s, t = protocol.requests(self.case)
        self.assertEqual(s, a)
        self.assertNotEqual(t, b)

    def test_command_and_frame_changes_fail_independently(self):
        a = self.answer
        self.assertEqual(evaluate.compare(self.case, [a, a])["status"], "passed")
        wrong = self.raw.replace("R 0 0", "R 1 0")
        diff = evaluate.compare(self.case, [("ok", wrong), a])
        self.assertEqual((diff["status"], diff["differing_pixels"]), ("failed", 0))
        self.assertFalse(diff["table_ink"]["match"])
        shifted = self.raw.replace("8 0 0 20", "8 1 0 20")
        layout = evaluate.compare(self.case, [("ok", shifted), a])
        self.assertEqual(layout["status"], "failed")
        self.assertTrue(layout["table_ink"]["match"])
        for bad in ("0 0 0 20 8 0 0 20 8|0|", self.raw.replace("32768", "0"), "1" + self.raw[1:]):
            with self.assertRaises(ValueError):
                evaluate.compare(self.case, [("ok", bad), a])

    def test_zero_width_still_requires_live_ink_and_text_coverage(self):
        c = self.case
        c.update(reference="/css/reference/blank.html", expected=[], surface=dict(table=[]))
        c["boxes"].pop()
        c["boxes"][0].update(width=0)
        c["boxes"][0]["children"][0].update(children=[dict(text_em=12, text_char_0=65)])
        items = c["layers"][0]["ink"]
        items[0].update(clip=True)
        items.append(dict(parent=1, fill=None, edges={}, label=dict(text="A", color=0, font={})))
        test, = protocol.requests(c)
        self.assertIn("text_char_0 65", test)
        value = ("0 0 0 0 8.3 0 0 20 8 1 0 3 8|2;C 0 0 0 8.3 R 0 0 20 8 32768 0 -1 1;"
                 "C 0 0 0 8.3 G 41 1 1 0 1 1 0 0 0 ff|")
        verdict = evaluate.compare(c, [("ok", value)])
        self.assertEqual(verdict["status"], "passed")
        self.assertEqual(verdict["table_ink"]["subject"]["roots"][0]["glyphs"], ["A"])
        for bad in (value.replace("C 0 0 0 8.3 ", ""), value.replace("ff", "00"),
                    value.replace("41", "42"), value.split(";C 0 0 0 8.3 G")[0] + "|"):
            with self.assertRaises(ValueError):
                evaluate.compare(c, [("ok", bad)])

    def test_dashed_stroke_not_a_solid_fill(self):
        edges = {k: [1, 255] for k in ("left", "top", "right", "bottom")}
        for layer in [self.case["layers"], self.case["expected"], self.case["surface"]["table"]]:
            layer[0]["ink"][1].update(fill=None, edges=edges, dashed=True)
        a = ("ok", self.raw.replace("32768 0 -1", "-1 1 255"))
        self.assertEqual(evaluate.compare(self.case, [a, a])["status"], "passed")
        self.case["surface"]["table"][0]["ink"][1]["dashed"] = False
        diff = evaluate.compare(self.case, [a, a])
        self.assertFalse(diff["table_ink"]["match"])
        self.assertEqual(diff["differing_pixels"], 0)

    def test_isolated_advance_not_part_of_the_flex_document(self):
        self.case["boxes"].append(dict(measure_text=True, text_em=12, text_char_0=65))
        self.case.update(before=[dict(self.case["boxes"][0], width=10)])
        live, fresh, probe = protocol.requests(self.case)
        self.assertIn("relayout", live)
        self.assertNotIn("relayout", fresh + probe)
        self.assertTrue(probe.startswith("layout "))
        original = [("ok", "1" + self.raw[1:]), self.answer, ("ok", "0 0 8 12")]
        report = evaluate.compare(self.case, original)["table_ink"]
        self.assertEqual(report["relayout_steps"], 1)
        self.assertEqual(report["probes"], [[[0, 0, 8, 12]]])
        with self.assertRaises(ValueError):
            evaluate.compare(self.case, original[:2])


if __name__ == "__main__":
    unittest.main()
