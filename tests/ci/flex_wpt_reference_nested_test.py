"""Independent block reference diagrams: explicit spacers and nested clamps."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, protocol, reference, reference_labels


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class NestedPanels(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(cls.folder, names)

    def case(self, name):
        def css(fixtures, _browser):
            fixtures[0]["nodes"][0]["default_family"] = "Example"
            return [[{"padding-left": "16px"}]]

        with patch.object(reference_labels, "computed_styles", side_effect=css):
            case, = reference.collect(self.folder / name, self.rows[name], object())
        changed = deepcopy(case)
        changed["expected"] = None
        self.assertEqual(protocol.requests(case), protocol.requests(changed))
        return case

    def test_numbered_rows_resolve_reference_spacers_and_external_stylesheet(self):
        positions = {"flex-start": [0, 50, 100], "flex-end": [50, 100, 150], "center": [25, 75, 125],
                     "space-around": [10, 80, 150], "space-between": [0, 75, 150], "stretch": [0, 70, 140]}
        for value, y in positions.items():
            case = self.case(f"align-content_{value}.html")
            requests = protocol.requests(case)
            self.assertEqual(len(requests), 4)
            self.assertTrue(requests[0].startswith("panel tiles "))
            self.assertEqual(requests, protocol.requests(dict(case, tile_controls=[])))
            self.assertEqual([key[0] for key, _ in case["tile_controls"][0]["items"]], list("123"))
            self.assertIn("align-content:" + value, case["boxes"][0]["style"])
            self.assertEqual([c["text_char_0"] for c in case["boxes"][0]["children"]], list(map(ord, "123")))
            self.assertEqual(case["expected"][0][1:], [[0, pos, 50, 50] for pos in y])
            actual = deepcopy(case["expected"])
            self.assertEqual(reference.compare(case, actual)["status"], "passed")
            actual[0][1][1] += 1
            self.assertEqual(reference.compare(case, actual)["status"], "failed")

    def test_min_and_max_constraints_on_different_levels_stay_at_their_source_nodes(self):
        for i in range(1, 5):
            case = self.case(f"flexbox-definite-sizes-{i:03}.html")
            self.assertEqual(case["expected"], [[0, 0, 100, 100, 0x008000]])
            host, = case["boxes"]
            child, = host["children"]
            leaf, = child["children"]
            limit = "min_height" if i <= 2 else "max_height"
            self.assertEqual((host if i % 2 else child)[limit], 100)
            self.assertNotIn(limit, child if i % 2 else host)
            self.assertEqual(leaf[limit + "_percent"], 100)
            frames = [[0, 0, 784 if i <= 2 else 100, 100], [0, 0, 100, 100], [0, 0, 100, 100]]
            if i > 2:
                self.assertTrue(case["body_overflow_hidden"])
                self.assertEqual(leaf["children"][0]["height"], 9999)
                frames.append([0, 0, 100, 9999])
            self.assertEqual(reference.compare(case, [frames])["status"], "passed")
            frames[2][3] -= 1
            self.assertEqual(reference.compare(case, [frames])["differing_pixels"], 100)

    def test_single_line_clamps_include_the_reference_border_and_innermost_paint(self):
        first, second, third = [self.case(f"flexbox-single-line-clamp-{i}.html") for i in range(1, 4)]
        self.assertEqual(first["boxes"][0]["children"][0]["style"], "box-sizing:border-box")
        self.assertEqual(first["expected"][1][:4], [0, 0, 150, 200])
        self.assertEqual(second["expected"][6][:4], [0, 102, 250, 102])
        self.assertEqual(second["boxes"][0]["children"][1]["children"][0]["width"], 500)
        self.assertEqual(third["expected"][-1], [0, 0, 10, 10, 0x800080])
        frames = [[0, 0, 784, 80], [0, 0, 150, 80], [0, 0, 10, 10]]
        self.assertEqual(reference.compare(third, [frames])["status"], "passed")
        frames[-1][3] += 1
        self.assertEqual(reference.compare(third, [frames])["differing_pixels"], 10)

    def test_reversed_order_uses_reference_labels_and_nonflex_text_probes(self):
        row = self.case("order/order-with-row-reverse.html")
        probes = [[[0, 0, w, 19]] for w in (20, 50, 30)]
        self.assertEqual(row["identities"], [["First,", "Second,", "Third"]])
        self.assertEqual([c["style"] for c in row["boxes"][0]["children"]], ["order:1", "order:0", "order:-1"])
        native = [[0, 0, 784, 51], [684, 16, 30, 19], [714, 16, 50, 19], [764, 16, 20, 19]]
        self.assertEqual(reference.compare(row, [native, *probes])["status"], "passed")
        column = self.case("order/order-with-column-reverse.html")
        native = [[0, 0, 784, 57], [0, 19, 784, 19], [0, 0, 784, 19], [0, 38, 784, 19]]
        self.assertEqual(reference.compare(column, [native, *probes])["status"], "passed")
        native[1], native[2] = native[2], native[1]
        self.assertEqual(reference.compare(column, [native, *probes])["status"], "failed")


if __name__ == "__main__":
    unittest.main()
