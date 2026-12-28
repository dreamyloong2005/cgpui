"""Orthogonal Ahem layout against the WPT's independent reference tree."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, protocol, reference, reference_writing
from flex_wpt_support.reference_writing_flow import reference as control_frames


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class OrthogonalTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(cls.folder, names)
        cls.cases = {}
        for suffix in ("010", "011", "012", "013", "014", "015", "slr-row-mix", "srl-row-mix"):
            name = f"flexbox-writing-mode-{suffix}.html"
            cls.cases[suffix], = reference.collect(cls.folder / name, cls.rows[name])

    def test_native_ahem_receives_words_and_inline_size_but_not_control_stretch(self):
        for case in self.cases.values():
            self.assertEqual(len(case["boxes"]), 4)
            for host in case["boxes"]:
                self.assertEqual(len(host["children"]), 6)
            changed = deepcopy(case)
            changed["expected"][0][1][2] += 1
            self.assertEqual(protocol.requests(changed), protocol.requests(case))
        children = self.cases["010"]["boxes"][0]["children"]
        self.assertEqual(children[0]["width"], 6)
        self.assertNotIn("height", children[0])
        self.assertEqual(children[4]["height"], 6)
        self.assertNotIn("width", children[4])
        self.assertEqual([children[4][f"word_{n}"] for n in range(3)], [12, 12, 12])
        self.assertTrue(children[4]["vertical"])

    def test_float_control_wraps_one_large_glyph_per_line_in_either_orientation(self):
        self.assertEqual(self.cases["010"]["expected"][2][5], [331, 15, 40, 10])
        self.assertEqual(self.cases["011"]["expected"][2][1], [131, 15, 10, 40])
        self.assertEqual(self.cases["012"]["expected"][2][1], [131, 447, 10, 40])
        self.assertEqual(self.cases["015"]["expected"][2][5], [331, 127, 40, 10])
        self.assertEqual(self.cases["013"]["expected"], self.cases["011"]["expected"])
        self.assertEqual(self.cases["014"]["expected"], self.cases["010"]["expected"])

    def test_sideways_reverses_the_inline_direction_and_preserves_cross_edges(self):
        left, right = self.cases["slr-row-mix"], self.cases["srl-row-mix"]
        self.assertEqual(left["expected"][0][1], [11, 447, 10, 40])
        self.assertEqual(right["expected"][0][1], [131, 15, 10, 40])
        self.assertTrue(left["boxes"][0]["children"][4]["sideways"])
        actual = deepcopy(left["expected"])
        self.assertEqual(reference.compare(left, actual)["status"], "passed")
        actual[3][6][1] += 1
        self.assertEqual(reference.compare(left, actual)["status"], "failed")

    def test_missing_margin_separator_cannot_silently_change_block_geometry(self):
        url = self.cases["013"]["reference"]
        doc = reference_writing._read(self.folder / url.rsplit("/", 1)[1], url)
        doc.roots[0]["children"].pop(1)
        with self.assertRaises(ValueError):
            control_frames(doc.roots[0])

    def test_padding_and_direction_are_checked_to_the_innermost_block(self):
        name = "flexbox-writing-mode-016.html"
        case, = reference.collect(self.folder / name, self.rows[name])
        self.assertEqual(len(case["boxes"]), 24)
        self.assertNotIn("width", case["boxes"][0])
        self.assertTrue(case["boxes"][0]["shrink_to_fit"])
        self.assertEqual(case["boxes"][3]["children"][0]["padding_left"], 6)
        self.assertEqual(case["expected"][0], [[0, 0, 16, 19], [2, 2, 12, 15], [3, 6, 6, 6]])
        self.assertEqual(case["expected"][20][2], [7, 10, 6, 6])
        actual = deepcopy(case["expected"])
        self.assertEqual(reference.compare(case, actual)["status"], "passed")
        actual[20][2][0] -= 4
        self.assertEqual(reference.compare(case, actual)["status"], "failed")


if __name__ == "__main__":
    unittest.main()
