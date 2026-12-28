"""Track definitions, named lines and implicit track generators in pinned WPT."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID
FR = ["grid-definition/fr-unit"+p+".html" for p in ("", "-with-percentage")]
HELD = [f"grid-definition/grid-auto-repeat-multiple-values-00{i}.html" for i in (2, 3)]
ROWS = "grid-definition/grid-template-rows-fit-content-001.html"
NESTED = "grid-definition/grid-item-grid-container-percentage-rows-002.html"
IMPLICIT = "implicit-grids/grid-support-grid-auto-columns-rows-003.html"
NAMES = [f"placement/grid-placement-using-named-grid-lines-00{i}.html" for i in (6, 7)]


def collect(names):
    refs = [s["references"][0] for s in inventory.inventory(GRID, names).values()
            if not s["references"][0].startswith("../")]
    return reftest.collect(GRID, inventory.inventory(GRID, names+refs), names, cascade.browser_path())


@unittest.skipUnless((GRID/ROWS).exists() and cascade.browser_path(), "requires pinned WPT and Chromium")
class DefinitionPanels(unittest.TestCase):
    def test_fr_and_negative_table_layer(self):
        rows = collect(FR)
        for name in FR:
            row, = rows[name]
            self.assertEqual(row["property"], "model-display", row)
            self.assertIn("1fr", row["declarations"])
            self.assertEqual(len(row["children"]), 11)
            self.assertEqual(row["children"][5]["fill_r"], 255)
            self.assertEqual(row["children"][2]["text_char_0"], 160)
            self.assertEqual(len(row["reference_case"]["children"]), 6)
            self.assertEqual(row["reference_case"]["children"][5]["fill_g"], 128)

    def test_repeat_and_percentage_panel_counts(self):
        rows = collect([*HELD, ROWS, NESTED])
        for name, count in zip([*HELD, ROWS, NESTED], [3, 9, 41, 8], strict=True):
            with self.subTest(name=name):
                self.assertEqual(len(rows[name]), count)
                for row in rows[name]:
                    self.assertEqual(row["kind"], "reftest", row)
                    self.assertNotEqual(reftest.compare(row, "")["status"], "passed")
        self.assertIn("repeat(auto-fit", rows[HELD[1]][2]["declarations"])
        self.assertEqual(rows[HELD[1]][2]["context"]["width"], 650)
        self.assertIn("grid-row", rows[ROWS][1]["children"][1]["declarations"])
        third = rows[NESTED][2]
        paint = "210 60 0 : "+" ".join(str(v) for rect in third["expected_rectangles"] for v in rect)
        self.assertIn("33.3333321", paint)
        self.assertEqual(reftest.compare(third, paint)["status"], "passed")
        altered = paint.replace("33.3333321", "33.3333331")
        self.assertEqual(reftest.compare(third, altered)["status"], "failed")

    def test_implicit_matrix_including_zero_explicit_tracks(self):
        rows = collect([IMPLICIT])[IMPLICIT]
        self.assertEqual(len(rows), 60)
        for i, row in enumerate(rows):
            self.assertEqual(row["kind"], "reftest", row)
            self.assertEqual(len(row["children"]), 1 + sum(divmod(i % 15 + 1, 4)))
            self.assertIn("grid-auto-rows:2px 3px", row["declarations"])
            self.assertEqual(row["context"]["width"], 50)
            self.assertEqual(protocol.request(0, row), protocol.request(0, dict(row, expected_rectangles=[])))

    def test_changed_names_use_a_retained_grid_and_the_original_template(self):
        rows = collect(NAMES)
        shifted, = rows[NAMES[0]]
        self.assertEqual(shifted["context"]["shift_x"], -100)
        self.assertEqual(shifted["context"]["shift_y"], -100)
        self.assertEqual(len(rows[NAMES[1]]), 3)
        for row in rows[NAMES[1]]:
            self.assertIn("quux", row["declarations"])
            self.assertIn("main", row["to"])
            self.assertIn("main", row["children"][0]["declarations"])


if __name__ == "__main__":
    unittest.main()
