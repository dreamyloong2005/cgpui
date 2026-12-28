"""Shared baseline participants must reach the native lane and Grid trees."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, lanes_baseline_subgrid as shared, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID
BASE = GRID / shared.PREFIX


class SharedBaselines(unittest.TestCase):
    def test_nonshared_nested_grid_and_loose_text_are_not_lifted(self):
        nodes = [dict(tag="div", parent=i-1, text="") for i in range(3)]
        styles = [{"display": "grid-lanes"}, {"display": "grid"}, {}]
        with self.assertRaises(ValueError):
            shared.tree(nodes, styles, 0, 3, False, True)
        styles[1]["grid-template-columns"] = "subgrid"
        nodes[1]["text"] = "unexpected"
        with self.assertRaises(ValueError):
            shared.tree(nodes, styles, 0, 3, False, True)

    @unittest.skipUnless(BASE.exists() and cascade.browser_path(), "requires pinned WPT and Chromium")
    def test_subgrid_baselines_preserve_all_labels_edges_and_axes(self):
        files = inventory.inventory(GRID, [p.relative_to(GRID).as_posix() for p in BASE.glob("*.html")])
        names = [n for n, item in files.items() if item.get("single_match")]
        results = reftest.collect(GRID, files, names, cascade.browser_path())
        self.assertEqual((len(results), sum(map(len, results.values()))), (18, 20))
        for name, cases in results.items():
            for row in cases:
                self.assertEqual(row["property"], "lane-baseline", row)
                target = row["reference_case"]
                self.assertNotEqual(protocol.request(0, row), protocol.request(0, target))
                self.assertIn("grid-lanes", row["declarations"])
                self.assertNotIn("grid-lanes", target["declarations"])
                self.assertEqual(reftest.compare(row, "")["status"], "failed")
                for query in (row, target):
                    frame = query["children"][1] if "-container-" in name else query["context"]
                    self.assertTrue(frame["baseline_tree"])
                    parts = list(protocol.flatten(query["children"]))
                    levels = sum("subgrid" in p.get("template", "") for p in parts)
                    self.assertEqual(levels, 3 if "-nested-" in name else
                                     2 if name.endswith("row-grid-lanes-item-baseline-subgrid-004.html") else 1)
                    if "-container-" in name:
                        self.assertEqual(sum(p.get("paint_label", False) for p in parts), 6)
                        self.assertEqual([p["border_top"] for p in parts if "subgrid" in p.get("template", "")], [9])
                    else:
                        self.assertTrue(all(p["underline"] for p in parts if "glyph_r" in p))
        rtl, = results[shared.PREFIX+"column-grid-lanes-item-baseline-subgrid-003.html"]
        self.assertTrue(rtl["children"][1]["children"][0]["rtl_word"])
        self.assertIn("direction:rtl", rtl["children"][0]["declarations"])


if __name__ == "__main__":
    unittest.main()
