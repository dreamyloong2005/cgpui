"""Viewport ink and whole-document geometry are independent acceptance checks."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, flows, inventory, protocol, reference, evaluate, panel_ink


class StrictPaint(unittest.TestCase):
    def setUp(self):
        self.case = dict(kind="reftest", comparison="strip-border-boxes",
                         boxes=[dict(children=[{}])], expected=[[[0, 0, 30, 10], [0, 0, 5, 10]]],
                         identities=[[("blue", {})]], surface=dict(strips=True, shells=[(None, {})]),
                         strip_controls=[[[[0, 0, 5, 10], ("blue", {})]]],
                         flow=dict(origin=[8, 8], gaps=[4], size=[800, 600]))

    def test_geometry_match_cannot_hide_a_color_change(self):
        frame = "0 0 30 10 0 0 5 10 | 1 R 0 0 5 10 "
        for rgb, expected, count in [("0 0 255", "passed", 0), ("0 0 254", "failed", 50)]:
            out = evaluate.compare(self.case, [("ok", frame + rgb)])
            self.assertEqual(out["status"], expected)
            self.assertEqual(out["viewport_ink"]["differing_pixels"], count)
            self.assertEqual(out["max_difference"], 0)

    def test_outside_the_viewport_is_still_a_strict_failure(self):
        self.case["flow"]["origin"][1] = 600
        out = evaluate.compare(self.case, [("ok", "0 0 30 10 1 0 5 10 | 1 R 1 0 5 10 0 0 255")])
        self.assertEqual(out["viewport_ink"]["differing_pixels"], 0)
        self.assertEqual(out["status"], "failed")
        self.assertEqual(out["max_difference"], 1)
        self.assertEqual(out["document_ink"]["differing_pixels"], 20)
        self.assertEqual(out["document_ink"]["first_difference"], [8, 600])

    def test_offscreen_paint_difference_fails_even_with_identical_geometry(self):
        self.case["flow"]["origin"][1] = 599
        frame = "0 0 30 10 0 0 5 10 | 1 R 0 0 5 10 0 0 254"
        out = evaluate.compare(self.case, [("ok", frame)])
        self.assertEqual(out["viewport_ink"]["differing_pixels"], 5)
        self.assertEqual(out["document_ink"]["differing_pixels"], 50)
        self.case["flow"]["origin"][1] += 1
        out = evaluate.compare(self.case, [("ok", frame)])
        self.assertEqual(out["viewport_ink"]["status"], "passed")
        self.assertEqual(out["max_difference"], 0)
        self.assertEqual(out["status"], "failed")
        self.assertEqual(out["document_ink"]["height"], 610)

    def test_invalid_or_omitted_paint_is_an_error(self):
        for stream in ("0", "2 R 0 0 10 10 0 0 255", "1 R nan 0 1 1 0 0 255",
                       "1 B 0 0 0 2 1 0 0 0", "1 R 0 0 4 3 266 5 4", "1 R 0 0 4 3 0 0 0 x"):
            with self.assertRaises(ValueError):
                list(panel_ink.rectangles(stream, [0, 0], set()))


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class PanelInk(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(cls.folder, names)

    def test_matrix_queries_include_source_ink_but_no_control_sizes(self):
        for mode in ("min", "max"):
            name = f"flex-container-{mode}-content-001.html"
            case, = flows.collect(self.folder / name, self.rows[name])
            queries = protocol.requests(case)
            self.assertEqual(len(queries), 48)
            self.assertTrue(all(q.startswith("panel ") for q in queries))
            self.assertTrue(all(q.endswith(" 255 -1 65535 16753920") for q in queries))
            changed = deepcopy(case)
            changed["expected"].clear()
            self.assertEqual(queries, protocol.requests(changed))
            self.assertEqual(case["surface"]["step"], 66 if mode == "max" else 50)

    def test_whole_strip_geometry_is_not_replaced_by_viewport(self):
        name = "flexbox-justify-content-horiz-004.xhtml"
        case, = reference.collect(self.folder / name, self.rows[name])
        queries = protocol.requests(case)
        self.assertEqual(len(queries), 27)
        self.assertTrue(all(q.startswith("panel ") for q in queries))
        changed = deepcopy(case)
        changed["expected"] = changed["flow"] = None
        self.assertEqual(queries, protocol.requests(changed))
        with self.assertRaises(ValueError):
            evaluate.compare(case, [("ok", "0 0 30 18 0 0 45 18")] * 27)


if __name__ == "__main__":
    unittest.main()
