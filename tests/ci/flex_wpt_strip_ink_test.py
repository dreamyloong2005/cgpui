"""Independent paint of overflow, mixed spacing and vertical strips."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, panel_ink, protocol, reference


class Overflow(unittest.TestCase):
    def setUp(self):
        self.case = dict(kind="reftest", comparison="strip-border-boxes",
                         boxes=[dict(children=[{}])], expected=[[[0, 0, 30, 10], [-15, 0, 5, 10]]],
                         identities=[[("blue", {})]], surface=dict(strips=True, shells=[(None, {})]),
                         strip_controls=[[[[-15, 0, 5, 10], ("blue", {})]]],
                         flow=dict(origin=[8, 8], gaps=[4], size=[800, 600]))
        self.draw = [("ok", "0 0 30 10 -15 0 5 10 | 1 R -15 0 5 10 0 0 255")]

    def test_negative_ink_is_retained_even_if_document_clips_it(self):
        self.assertEqual(panel_ink.compare(self.case, self.draw, reference.compare)["status"], "passed")
        original = protocol.requests(self.case)
        self.case["strip_controls"][0][0][1] = ("red", {})
        self.assertEqual(protocol.requests(self.case), original)
        result = panel_ink.compare(self.case, self.draw, reference.compare)
        self.assertEqual(result["status"], "failed")
        self.assertEqual(result["max_difference"], 0)
        self.assertEqual(result["document_ink"]["differing_pixels"], 0)
        self.assertEqual(result["strip_ink"][0]["differing_pixels"], 50)

    def test_same_colour_dotted_and_dashed_native_strokes(self):
        def border(kind):
            return (None, {side: [1, kind, "teal"] for side in ("top", "right", "bottom", "left")})
        self.case.update(expected=[[[0, 0, 30, 10], [1, 1, 20, 8]]],
                         strip_controls=[[([0, 0, 30, 10], border("dotted")), ([1, 1, 20, 8], border("dashed"))]],
                         identities=[[border("dashed")]], surface=dict(strips=True, shells=[border("dotted")]))
        head = "0 0 30 10 1 1 20 8 | "
        draws = "B 1 0 0 30 10 0 128 128 B 1 1 1 20 8 0 128 128"
        draw = [("ok", head + "2 " + draws)]
        out = panel_ink.compare(self.case, draw, reference.compare)
        self.assertEqual(out["status"], "passed")
        with self.assertRaises(ValueError):
            panel_ink.compare(self.case, [("ok", head + "1 B 1 1 1 20 8 0 128 128")], reference.compare)
        for style in ("solid", "dotted"):
            bad = deepcopy(self.case)
            bad["identities"] = [[border(style)]]
            out = panel_ink.compare(bad, draw, reference.compare)
            self.assertEqual(out["status"], "failed")
            self.assertGreater(out["strip_ink"][0]["differing_pixels"], 0)


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Strips(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        for name, row in inventory.inventory(folder, names).items():
            if name.startswith("flexbox-justify-content-") and name.endswith(".xhtml") and row["urls"]:
                case, = reference.collect(folder / name, row)
                cls.cases[Path(name).stem.removeprefix("flexbox-justify-content-")] = case

    def test_all_405_native_panels_keep_the_control_private(self):
        self.assertEqual(len(self.cases), 15)
        for name, case in self.cases.items():
            queries = protocol.requests(case)
            self.assertEqual(len(queries), 27)
            for box, query in zip(case["boxes"], queries, strict=True):
                prefix = "panel strips " + protocol.request(box).removeprefix("layout ") + " "
                self.assertTrue(query.startswith(prefix), name)
                self.assertEqual(len(query.removeprefix(prefix).split()), 2 + 3 * len(box["children"]))
            changed = deepcopy(case)
            changed["expected"] = changed["strip_controls"] = changed["flow"] = None
            self.assertEqual(protocol.requests(changed), queries)

    def test_vertical_and_rtl_reference_order_and_colours(self):
        case = self.cases["vert-006"]
        self.assertEqual(case["strip_controls"][2][0][1][0], "orange")
        self.assertEqual(case["identities"][2][0][0], "lightgreen")
        self.assertEqual(self.cases["horiz-006"]["strip_controls"][2][0][1][0], "orange")
        case = self.cases["vert-004"]
        self.assertEqual(case["strip_controls"][8][0][0][1], -122)
        self.assertEqual(case["strip_controls"][8][0][1][1]["left"], [1, "solid", "purple"])
        self.assertEqual(case["strip_controls"][8][2][1][1]["top"], [2, "dashed", "teal"])
        self.assertEqual(self.cases["horiz-002"]["strip_controls"][1][0][1][1]["top"],
                         [1, "dotted", "black"])
        before = deepcopy(case["strip_controls"])
        case = deepcopy(case)
        case["identities"][8][0][1]["left"][2] = "green"
        self.assertEqual(before, case["strip_controls"])

