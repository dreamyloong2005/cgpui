"""Guard normal flow, shrink-to-fit overflow and genuinely blank viewport paint."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, floats_ink, floats_ink_control, flow_float, flows, inventory, protocol


class FloatsInk(unittest.TestCase):
    @unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox sources")
    def test_independent_inputs_and_anonymous_runs(self):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        modes = []
        with patch.object(flow_float, "defaults", return_value=("Example", 16)):
            for name, row in inventory.inventory(folder, names).items():
                if not (name.startswith("flexbox_") and flow_float.TARGET.fullmatch(name)
                        or name == "multiline-shrink-to-fit.html"):
                    continue
                case, = flows.collect(folder / name, row, object())
                lines = protocol.requests(case)
                self.assertEqual(lines, protocol.requests(dict(case, expected=None, floats_controls=[], reference="")))
                modes.extend(q.split()[1] for q in lines if q.startswith(("panel self ", "panel generated ")))
                if case["comparison"] == "float-context":
                    words = sum(len(i["text"].split()) for i in case["floats_controls"][0])
                    self.assertEqual(sum(q.startswith("panel glyph ") for q in lines), words)
                if case["comparison"] == "float-viewport":
                    self.assertIn("text_anonymous 1", lines[0])
                    self.assertEqual(len(lines), 2)
        self.assertCountEqual(modes, ["self"]*9 + ["generated"]*2)

    def test_blank_cannot_hide_a_missing_or_leaking_failure_flag(self):
        source = [dict(fill=-1, edge=-1), dict(fill=0xff0000, edge=-1), dict(fill=-1, edge=-1, text="X")]
        case = dict(kind="flows", comparison="float-viewport", floated=False, expected=[], floats_controls=[[]],
                    surface=dict(floats=[source]), boxes=[dict(children=[dict(children=[{}])]), {}])
        root = "0 0 784 0 0 -40 784 20 0 -40 10 20|"
        red = "R 0 -40 784 20 255 0 0"
        glyph = "G 58 1 0 -30 1 1 0 0 0 ff"

        def compare(ink):
            return evaluate.compare(case, [("ok", root+ink), ("ok", "0 0 10 20")])

        good = compare(f"2 {red} {glyph}")
        self.assertEqual(good["status"], "passed")
        self.assertEqual(good["floats_ink"][0]["visible_pixels"], 0)
        bad = compare(f"2 {red} {glyph}".replace("-30", "-8"))
        self.assertEqual(bad["actual"], good["actual"])
        self.assertEqual(bad["status"], "failed")
        self.assertEqual(bad["floats_ink"][0]["visible_pixels"], 1)
        for part in (red, glyph):
            with self.assertRaises(ValueError):
                compare("1 " + part)

    def test_control_places_its_own_word_inside_transparent_border(self):
        cell = dict(fill=0xff0000, edge=-1, index=0, style={}, widths=[2]*4, text="x")
        view = [[0, 0, 12, 12]]
        atlas = "4 8 8 atlas 1 0 0" + " G 78 1 0 0 1 1 0 0 0 ff"*4

        def panel(x):
            ink = f"2 R 0 0 12 12 255 0 0 G 78 1 {x} 2 1 1 0 0 0 ff"
            return floats_ink._panel([cell], [cell], view, view, ink, iter([atlas]))

        self.assertTrue(panel(2)["match"])
        self.assertFalse(panel(3)["match"])

    def test_painted_overflow_beyond_float_is_required_even_when_all_boxes_match(self):
        colors = [[0xff0000, 0x00ff00]]
        target = [[[0, 0, 8, 8, 0xff0000], [8, 0, 8, 8, 0x00ff00]]]
        case = dict(kind="flows", comparison="multiline-float-rgb", boxes=[dict(children=[{}])],
                    colors=colors, expected=target, **floats_ink_control.columns(colors, target))
        data = "0 0 8 8 8 0 8 8|2 R 0 0 8 8 255 0 0 R 8 0 8 8 0 255 0"
        good = evaluate.compare(case, [("ok", data)])
        bad = evaluate.compare(case, [("ok", data.replace("R 8", "R 9"))])
        self.assertEqual(good["status"], "passed")
        self.assertEqual(good["actual"], bad["actual"])
        self.assertEqual(bad["status"], "failed")
        self.assertEqual(bad["floats_ink"][0]["viewport"], [0, 0, 16, 8])


if __name__ == "__main__":
    unittest.main()
