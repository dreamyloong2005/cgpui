"""Self alignment must keep layout evidence and compare independent panel ink."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, inventory, protocol, reference, reference_self, self_ink, self_ink_stream, visual_pixels


class StrokeTests(unittest.TestCase):
    def test_glyph_and_control_each_affect_the_verdict(self):
        host = dict(fill=-1, edge=-1, style={}, widths=[0]*4)
        label = dict(host, fill=255, text="a", index=1)
        case = dict(surface={"self": [[host, label]]}, self_controls=[[host, deepcopy(label)]],
                    boxes=[dict(children=[{}])])
        glyph = "G 61 1 0 0 1 1 0 0 0 ff"
        probe = "1 1 1 atlas 1 0 0 " + " ".join([glyph]*4)
        raw = "0 0 5 5 0 0 2 1|2 R 0 0 2 1 0 0 255 "
        def compare(draw, status="passed"):
            def geometry(case, frames):
                return dict(status=status, control=[[[0,0,5,5], [0,0,2,1]]], probes=[])
            return self_ink.compare(case, [("ok", raw+draw), ("ok", probe)], geometry)
        self.assertEqual(compare(glyph)["status"], "passed")
        self.assertEqual(compare(glyph, "failed")["status"], "failed")
        self.assertEqual(compare(glyph.replace("ff", "7f"))["status"], "failed")
        case["self_controls"][0][1]["fill"] = 0
        self.assertEqual(compare(glyph)["status"], "failed")
        for malformed in ["", glyph+" foo", glyph.replace("61", "62")]:
            with self.assertRaises(ValueError):
                compare(malformed)

    def test_only_expanded_strokes_may_exceed_128(self):
        commands = "129 " + "R 0 0 1 1 0 0 0 " * 129
        with self.assertRaises(ValueError):
            visual_pixels.render([0, 0, 4, 4], commands)
        with self.assertRaises(ValueError):
            list(self_ink_stream.actual(commands, [dict(fill=0, edge=-1)]*129, 0, 0))
        with self.assertRaises(ValueError):
            visual_pixels.render([0, 0, 4, 4], "4097", expanded_strokes=True)
        native = "1 B 1 -40 0 500 20 0 0 255"
        source = [dict(fill=-1, edge=255, widths=[1]*4, stroke="dashed")]
        strokes = list(self_ink_stream.actual(native, source, 45, 0))
        self.assertGreater(len(strokes), 128)
        self.assertTrue(self_ink_stream.image([0, 0, 510, 21], strokes)[1]["sha256"])
        for invalid in [native.replace("255", "0"), native+" 0", native.replace("B 1", "R")]:
            with self.assertRaises(ValueError):
                list(self_ink_stream.actual(invalid, source, 45, 0))


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class SelfInkTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        with patch.object(reference_self, "defaults", return_value=("Example", 16)):
            cls.cases = [reference.collect(folder / name, row, object())[0]
                         for name, row in rows.items() if reference_self.TARGET.fullmatch(name)]

    def test_each_panel_preserves_geometry_and_word_probes(self):
        self.assertEqual(len(self.cases), 25)
        panels = 0
        for case in self.cases:
            with self.subTest(case=case["name"]):
                inputs = protocol.requests(case)
                n = len(case["self_controls"])
                panels += n
                self.assertTrue(n and all(line.startswith("panel self ") for line in inputs[:n]))
                self.assertEqual(inputs[n:len(case["boxes"])], list(map(protocol.request, case["boxes"][n:])))
                self.assertTrue(inputs[len(case["boxes"])].startswith("panel glyph "))
                changed = deepcopy(case)
                changed.update(expected=[], self_controls=[])
                self.assertEqual(inputs, protocol.requests(changed))
        self.assertEqual(panels, 57)
