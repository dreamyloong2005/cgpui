"""Intrinsic lane baseline references must be independent native Grid layouts."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, lanes_baseline_intrinsic as intrinsic, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID
BASE = (GRID / intrinsic.PREFIX).parent


class IntrinsicBaselines(unittest.TestCase):
    def test_unknown_sideways_direction_and_nested_breaks_rejected(self):
        with self.assertRaises(ValueError):
            intrinsic._physical({"writing-mode": "sideways-rl", "text-orientation": "sideways", "direction": "rtl"})
        nodes = [dict(tag="div", parent=i-1, text="É" if i else "", line=i) for i in range(3)]
        styles = [{"display": "grid-lanes"}, {"font-family": "Ahem"}, {}]
        with self.assertRaises(ValueError):
            list(intrinsic.panels(dict(nodes=nodes), styles, True))

    @unittest.skipUnless(BASE.exists() and cascade.browser_path(), "requires pinned WPT and Chromium")
    def test_struts_breaks_and_spanners_reach_both_track_algorithms(self):
        files = inventory.inventory(GRID, [p.relative_to(GRID).as_posix() for p in BASE.glob("*.html")])
        names = sorted(k for k, item in files.items() if item.get("single_match") and k.startswith(intrinsic.PREFIX))
        results = reftest.collect(GRID, files, names, cascade.browser_path())
        self.assertEqual([len(results[k]) for k in names], [4, 5, 2, 4, 4, 2, 2])
        for k, rows in results.items():
            for i, row in enumerate(rows):
                match = row["reference_case"]
                self.assertIn("display:grid-lanes", row["declarations"])
                self.assertNotIn("grid-lanes", match["declarations"])
                self.assertNotEqual(protocol.request(0, row), protocol.request(0, match))
                self.assertEqual(row["panel_index"], i)
                self.assertTrue(all(q["context"]["native_baselines"] for q in (row, match)))
        self.assertEqual([b["baseline_y"] for b in results[names[0]][0]["children"]], [60, 0])
        line = results[names[1]][1]["children"][0]
        self.assertEqual([line[f"word_{i}"] for i in range(5)], [20, -2, 20, -2, 20])
        self.assertIn("direction:rtl", results[names[2]][0]["declarations"])
        self.assertIn("grid-row-end:span 3", results[names[4]][0]["children"][1]["declarations"])
        row = results[names[-1]][1]
        self.assertEqual(row["context"]["width"], 200)
        short = "200 200 : 0 0 200 200 211 211 211 72.5 0 10 8 0 0 0"
        self.assertEqual(reftest.compare(row, short, [("ok", short)])["status"], "failed")
        trace = short + "".join(f" {i*15} 20 10 8 0 0 0" for i in range(9))
        self.assertEqual(reftest.compare(row, trace, [("ok", trace)])["status"], "passed")
        for bad in (trace.replace("72.5", "72.51"), trace+" 0 0 1 1 300 0 0"):
            self.assertEqual(reftest.compare(row, bad, [("ok", trace)])["status"], "failed")


if __name__ == "__main__":
    unittest.main()
