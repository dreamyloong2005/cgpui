"""Verify independent references and retained Grid/Flex reflow inputs."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, flex_containers, inventory, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID


@unittest.skipUnless((GRID/flex_containers.ORTHOGONAL).exists() and cascade.browser_path(),
                     "requires pinned WPT and Chromium")
class FlexContainers(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        names = flex_containers.NAMES
        cls.rows = reftest.collect(GRID, inventory.inventory(GRID, names), names, cascade.browser_path())

    def test_columns_keep_separate_basis_and_minimum_inputs(self):
        requests = []
        for index, name in enumerate(flex_containers.COLUMNS):
            row, = self.rows[name]
            self.assertEqual(row["property"], "external-flex-column", row)
            flex, grid = row["children"]
            self.assertEqual((flex["width"], grid["width_percent"]), (100, 100))
            self.assertEqual(grid.get("min_height"), None if index == 0 else 0)
            self.assertEqual(grid.get("height"), 100 if index == 2 else None)
            self.assertEqual(grid.get("basis_percent"), None if index == 2 else 0)
            run, = grid["children"]
            self.assertEqual((run["min_width"], run["min_content"], run["max_content"]), (0, 100, 250))
            self.assertNotIn("height", run)
            requests.append(protocol.request(0, row))
        self.assertEqual(len(set(requests)), 3)

    def test_orthogonal_width_is_an_output(self):
        row, = self.rows[flex_containers.ORTHOGONAL]
        self.assertEqual(row["property"], "external-flex-orthogonal", row)
        self.assertTrue(row["context"]["hidden"])
        grid, sibling = row["children"]
        self.assertFalse(grid.keys() & {"width", "min_width", "max_content"})
        run, first, last = grid["children"]
        self.assertEqual(run["declarations"], "writing-mode:vertical-rl")
        self.assertEqual([first["height"], last["height"]], [100, 100])
        self.assertEqual(sibling["text_char_0"], ord("t"))
        self.assertEqual(sibling["fill_r"], 255)

    def test_changed_reference_changes_verdict_but_not_native_request(self):
        green = "0 0 100 100 0 128 0"
        for name, (row,) in self.rows.items():
            self.assertEqual(reftest.compare(row, green)["status"], "passed", name)
            altered = row | dict(expected_rectangles=[[0, 0, 100, 99, 0, 128, 0]])
            self.assertEqual(protocol.request(0, row), protocol.request(0, altered))
            self.assertEqual(reftest.compare(altered, green)["status"], "failed", name)


if __name__ == "__main__":
    unittest.main()
