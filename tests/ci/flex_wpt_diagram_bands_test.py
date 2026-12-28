"""Hard-stop CSS backgrounds in the test host, before and after coverage."""
from copy import deepcopy
from pathlib import Path
import re
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference


class DiagramBands(unittest.TestCase):
    def setUp(self):
        self.fill = dict(axis="bottom", repeat=True, bands=[[0, 2, 255], [2, 4, 0]])
        self.case = dict(kind="reftest", comparison="caption-relative-solid-rgb", diagram=True,
                         boxes=[dict(width=5, height=5, children=[dict(width=5)])],
                         layers=[dict(index=0, colors=[self.fill, 32768])], expected=[[0, 0, 5, 5, 32768]])
        self.prefix = "0 0 0 5 5 0 0 5 5|5 5 4 "
        self.base = "0 0 5 2 255 0 0 2 5 2 0 0 0 4 5 1 255 0 "

    def compare(self, base, front="0 0 5 5 32768 0"):
        return evaluate.compare(self.case, [("ok", self.prefix + base + front)])

    def test_repeat_preserves_partial_last_band(self):
        self.assertIn(" bands 0 bottom 1 2 0 2 255 2 4 0", protocol.requests(self.case)[0])
        good = self.compare(self.base)
        self.assertEqual(good["status"], "passed")
        self.assertEqual(good["diagram_ink"]["host_bands"], [3])
        exposed = self.compare(self.base, "0 0 5 4 32768 0")
        self.assertEqual((exposed["status"], exposed["differing_pixels"]), ("failed", 0))
        self.assertEqual(exposed["diagram_ink"]["differing_pixels"], 5)

    def test_covered_missing_or_clipped_bands_rejected(self):
        for base in ["", self.base.replace("5 2", "4 2", 1),
                     self.base.replace("255 0", "255 1 0 0 4 2", 1)]:
            with self.assertRaises(ValueError):
                self.compare(base)

    def test_reject_noncontiguous_stops_and_child_gradients(self):
        self.fill["bands"][1][0] = 3
        with self.assertRaises(ValueError):
            protocol.requests(self.case)
        self.fill["bands"][1][0] = 2
        self.case["layers"][0]["colors"].reverse()
        with self.assertRaises(ValueError):
            protocol.requests(self.case)

    @unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
    def test_all_alignment_gradients_come_from_test_not_control(self):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cases = [reference.collect(folder / path, row)[0] for path, row in inventory.inventory(folder, names).items()
                 if re.fullmatch(r"(?:(?:align|justify)-content-00[1-5]|align-items-00[1-3])\.htm", path)]
        self.assertEqual(len(cases), 13)
        for case in cases:
            query, = protocol.requests(case)
            self.assertTrue(query.startswith("paint observed "))
            self.assertIn(" bands 0 ", query)
            self.assertEqual(protocol.requests(dict(case, expected=[])), [query])
            other = deepcopy(case)
            other["layers"][0]["colors"][0]["bands"][-1][-1] ^= 1
            self.assertNotEqual(protocol.requests(other), [query])
