"""Visible float overflow and reverse-wrap baselines against table controls."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, flow_multiline, flows, inventory, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "needs pinned Flexbox sources")
class Multiline(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        with patch.object(flow_multiline, "defaults", return_value=("Times New Roman", 16)):
            def case(stem):
                path = folder / (stem + ".html")
                check, = flows.collect(path, rows[path.name], object())
                return check
            cls.columns = case("multiline-shrink-to-fit")
            cls.rows = case("multiline-reverse-wrap-baseline")

    def test_geometry_never_sent_to_native_probe(self):
        for case, requests in ((self.columns, 4), (self.rows, 15)):
            before = protocol.requests(case)
            self.assertEqual(len(before), requests)
            self.assertEqual(protocol.requests(dict(case, expected=None, reference=None)), before)
            self.assertEqual(flows.compare(case, [])["status"], "failed")

    def test_float_width_is_not_the_table_width(self):
        case = self.columns
        self.assertTrue(all(b["shrink_to_fit"] and "width" not in b for b in case["boxes"]))
        self.assertEqual([b["available_width"] for b in case["boxes"]], [784, 784, 150, 150])
        self.assertEqual([r[0][2] for r in case["expected"]], [100, 100, 100, 150])
        self.assertEqual(case["expected"][1][1][2], 200)
        column = [[0, 0, 100, 60], [0, 0, 100, 20], [0, 20, 100, 10], [0, 30, 100, 10], [0, 40, 100, 20]]
        items = [[0, 0, 100, 20], [0, 20, 100, 10], [100, 0, 100, 10], [100, 10, 100, 20]]
        actual = [column, [[0, 0, 200, 30], *items], column, [[0, 0, 150, 35], *items]]
        self.assertEqual(flows.compare(case, actual)["status"], "passed")
        actual[3][0][2] += 50
        self.assertEqual(flows.compare(case, actual)["status"], "failed")

    def test_cell_strut_and_wrap_reverse_label_positions(self):
        case = self.rows
        panels, probes = case["boxes"][:3], case["boxes"][3:]
        self.assertTrue(all("wrap-reverse" in b["style"] for b in panels))
        self.assertTrue(all(b["measure_baseline"] and b["measure_text"] for b in probes))
        actual = []
        for top in (5, 0):
            actual.append([[0, 0, 200, 105], [0, 45, 100, 60], [100, 45, 100, 20],
                           [0, top, 100, 20], [100, top, 100, 40]])
        actual.append([[0, 0, 300, 100], [0, 0, 100, 100], [100, 60, 100, 20], [200, 60, 100, 40]])
        actual.extend([[0, 15, 48, 20*lines]] for lines in (1, 2, 3, 1, 1, 2, 3, 1, 1, 1, 1, 2))
        self.assertEqual(flows.compare(case, actual)["status"], "passed")
        altered = deepcopy(case)
        altered["colors"][2][2][1] = "changed"
        self.assertEqual(flows.compare(altered, actual)["status"], "failed")
        actual[2][2][1] += 20
        self.assertEqual(flows.compare(case, actual)["status"], "failed")
