"""Independent Grid / multicol controls for rotated and floated lane baselines."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, lanes_baseline_floats as floats
from grid_wpt_support import lanes_baseline_gallery as gallery, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID
BASE = GRID / "grid-lanes/baseline"


class GalleryBaselines(unittest.TestCase):
    def test_direction_and_asymmetric_frames_are_checked(self):
        s = {"font-family": "monospace", "writing-mode": "sideways-lr", "direction": "rtl"}
        self.assertEqual(gallery._axis(s | {"width": "15px"}, "sideways-lr", True)["height"], "15px")
        for invalid in ({"direction": "ltr"}, {"padding-left": "5px"}, {"writing-mode": "vertical-lr"}):
            with self.assertRaises(ValueError):
                gallery._axis(s | invalid, "sideways-lr", True)
        with self.assertRaises(ValueError):
            floats.shell([{"wrapper": [{}, {"width": "600px"}]}])

    @unittest.skipUnless(BASE.exists() and cascade.browser_path(), "requires pinned WPT and Chromium")
    def test_authored_variants_reach_the_native_trees(self):
        files = inventory.inventory(GRID, [p.relative_to(GRID).as_posix() for p in BASE.glob("*.html")])
        names = sorted(k for k, item in files.items() if item.get("single_match") and (
            k.startswith(floats.PREFIX) or gallery.PATH.fullmatch(item["references"][0])))
        results = reftest.collect(GRID, files, names, cascade.browser_path())
        self.assertEqual([len(results[k]) for k in names], [6, 4, 6, 4, 24, 37, 22, 15])
        for k in names:
            for row in results[k]:
                ref = row["reference_case"]
                self.assertNotEqual(protocol.request(0, row), protocol.request(0, ref))
                self.assertIn("grid-lanes", row["declarations"])
                self.assertNotIn("grid-lanes", ref["declarations"])
                if k in names[:4]:
                    a, b = row["children"][1], ref["children"][1]
                    self.assertTrue(a["native_baselines"])
                    self.assertEqual(b["columns"], 2)
                    self.assertTrue(row["children"][0]["label_bold"])
                    self.assertEqual([chr(c["text_char_0"]) for c in a["children"]], list("ABCD"))
                    self.assertEqual([chr(c["text_char_0"]) for c in b["children"]], list("ACBD"))
                elif k == names[4]:
                    self.assertTrue(all(b["ahem_block"] and b["word_1"] == -2 for b in row["children"]))
                else:
                    self.assertEqual(len(row["children"]), 4)
                    self.assertTrue(all(b["hidden_block"] and b["paint_label"] for b in row["children"]))
        self.assertEqual([r["context"]["host_rtl"] for r in results[names[0]]], [False, True]*3)
        self.assertEqual({r["gallery_mode"] for k in names[:4] for r in results[k]},
                         {"", "vertical-lr", "vertical-rl", "sideways-lr", "sideways-rl"})
        self.assertTrue(results[names[2]][0]["context"]["last"])
        self.assertIn("align-content:last baseline", results[names[4]][6]["children"][0]["declarations"])
        self.assertIn("align-self:self-start",
                      results[names[4]][0]["reference_case"]["children"][0]["declarations"])
        self.assertTrue(results[names[5]][10]["children"][0]["hidden_before"])


if __name__ == "__main__":
    unittest.main()
