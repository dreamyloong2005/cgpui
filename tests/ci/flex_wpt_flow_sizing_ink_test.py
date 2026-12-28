"""Compare sizing surfaces without transmitting the match page to the native host."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, flow_ratio, flows, inventory, protocol, sizing_ink, sizing_ink_stream


class SizingPixels(unittest.TestCase):
    def test_unchanged_geometry_does_not_hide_an_incorrect_radius_or_edge(self):
        circle = dict(style={}, widths=[2]*4, edge=255, radius=50, fill=-1)
        frames = [[0, 0, 20, 20]]
        def ring(radius=10, edge=2):
            raw = f"1 0 S 0 0 20 20 O {radius} {edge} 255"
            return sizing_ink._pair([circle], [circle], frames, frames, raw, iter(()))
        self.assertTrue(ring()["match"])
        self.assertFalse(ring(radius=8)["match"])
        self.assertFalse(ring(edge=3)["match"])

    def test_vertical_ink_and_box_checks_are_both_required(self):
        item = dict(style={"writing-mode": "vertical-rl"}, ahem=8, text="OK",
                    fill=-1, widths=[0]*4, radius=0)
        case = dict(surface=dict(sizing=[[item]]), sizing_controls=[[item]], boxes=[{}])
        def compare(status, x=0):
            def geometry(_, frames):
                return dict(status=status, control=frames[0])
            return sizing_ink.compare(case, [("ok", f"0 0 8 16|1 0 S {x} 0 8 16 R 0")], geometry)
        self.assertEqual(compare("passed")["status"], "passed")
        self.assertEqual(compare("passed", 1)["status"], "failed")
        result = compare("failed")
        self.assertTrue(result["sizing_ink"][0]["match"])
        self.assertEqual(result["status"], "failed")

    def test_clip_excludes_pixels_but_still_checks_the_invisible_upload(self):
        stream = "1 1 0 0 4 4 G 61 1 0 5 1 1 0 0 0 ff"
        plane = sizing_ink_stream.actual(stream)
        self.assertEqual(plane.words, ["a"])
        self.assertFalse(plane.commands)
        with self.assertRaises(ValueError):
            sizing_ink_stream.actual(stream[:-2] + "00")
        with self.assertRaises(ValueError):
            sizing_ink_stream.actual(stream + " 0")


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox sources")
class SizingInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        with patch.object(flows, "defaults", return_value=("Example", 16)), \
             patch("flex_wpt_support.flow_margins.defaults", return_value=("Example", 16)):
            cls.cases = [case for name in (flow_ratio.NAME, "auto-margins-001.html", "flex-basis-011.html")
                         for case in flows.collect(folder / name, rows[name], object())]

    def test_reference_cannot_affect_queries(self):
        for case in self.cases:
            self.assertEqual(case["kind"], "flows")
            self.assertEqual(len(case["sizing_controls"]), len(case["surface"]["sizing"]))
            query = protocol.requests(case)
            self.assertTrue(query[0].startswith("panel sizing "))
            self.assertEqual(query, protocol.requests(dict(case, sizing_controls=[], expected=None)))

    def test_percentage_column_probes_are_preserved(self):
        case = self.cases[-1]
        self.assertEqual(case["comparison"], "stretched-column-basis")
        queries = protocol.requests(case)
        self.assertEqual(queries[1:3], list(map(protocol.request, case["boxes"][1:])))
        self.assertEqual(sum(q.startswith("panel glyph ") for q in queries), 2)

    def test_radius_is_subject_data(self):
        case = deepcopy(self.cases[-2])
        before = protocol.requests(case)
        case["surface"]["sizing"][2][0]["radius"] = 0
        after = protocol.requests(case)
        self.assertEqual(before[:2], after[:2])
        self.assertNotEqual(before[2], after[2])


if __name__ == "__main__":
    unittest.main()
