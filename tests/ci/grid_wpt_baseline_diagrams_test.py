"""Every É and every independently sized float must participate in the comparison."""
from copy import deepcopy
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import baseline_diagrams as baseline, protocol, reftest


class BaselineDiagrams(unittest.TestCase):
    def setUp(self):
        self.tree = [dict(tag=t, text=v, parent=p, line=i) for i, (t, v, p) in enumerate([
            ("p", "baseline", -1), ("div", "", -1), ("div", "É", 1)])]
        font = {"text-orientation": "sideways", "font-size": "20px",
                "line-height": "20px", "font-family": "Ahem"}
        self.area = dict(font, display="inline-block", width="32px")
        frame = dict(font, **{"background-color": "rgb(1, 2, 3)", "float": "left"})
        self.css = [{}, dict(frame, display="grid"), dict(font)]
        self.reference = [{}, frame, dict(font, display="inline-block")]

    def row(self):
        result, = baseline.requests(self.tree, self.css, self.tree, self.reference, "ref.html")
        return result

    def test_ink_and_advance(self):
        row = self.row()
        self.assertTrue(baseline.matches(self.tree, self.css))
        self.assertEqual(row["children"][0]["word_0"], 20)
        self.assertNotIn("available_width", row["context"])
        self.assertEqual(row["expected_rectangles"], [
            [32, 32, 20, 20, 1, 2, 3], [32, 32, 20, 16, 0, 0, 0]])
        paint = "32 32 20 20 1 2 3 32 32 20 16 0 0 0"
        self.assertEqual(reftest.compare(row, paint)["status"], "passed")
        for bad in (paint.replace("16", "16.1"), paint.replace("16", "20"), "", paint + " 1 2 3 4 5 6 7"):
            self.assertEqual(reftest.compare(row, bad)["status"], "failed")

    def test_sideways_reference_does_not_change_query(self):
        for mode in ("vertical-lr", "vertical-rl"):
            for styles in (self.css, self.reference):
                for s in styles[1:]:
                    s["writing-mode"] = mode
            row = self.row()
            self.assertEqual(row["expected_rectangles"][-1], [36, 32, 16, 20, 0, 0, 0])
            self.reference[2]["padding-top"] = "1px"
            shifted = self.row()
            del self.reference[2]["padding-top"]
            self.assertNotEqual(row["expected_rectangles"], shifted["expected_rectangles"])
            self.assertEqual(protocol.request(0, row), protocol.request(0, shifted))

    def test_fixed_inline_area_retains_child_baseline_and_rtl(self):
        tree = deepcopy(self.tree)
        tree[2]["parent"] = 2
        tree.insert(2, dict(tree[1], parent=1))
        css = [*self.reference[:2], self.area, self.reference[2]]
        for s in css[1:]:
            s["direction"] = "rtl"
        row, = baseline.requests(self.tree, self.css, tree, css, "ref")
        self.assertEqual(row["expected_rectangles"][0][2], 32)
        self.assertEqual(row["expected_rectangles"][1], [44, 32, 20, 16, 0, 0, 0])
        self.area["padding-left"] = "5px"
        with self.assertRaises(ValueError):
            baseline.requests(self.tree, self.css, tree, css, "ref")

    def test_orthogonal_inline_block_exposes_synthesized_baseline(self):
        self.reference[2]["writing-mode"] = "vertical-lr"
        # Orthogonal baseline is the under margin edge: the outer
        # 20px strut adds 4px descent and never changes the glyph ink.
        self.assertEqual(self.row()["expected_rectangles"],
                         [[32, 32, 20, 24, 1, 2, 3], [36, 32, 16, 20, 0, 0, 0]])

    def test_reject_unmodeled_styles_and_unpaired_clears(self):
        for i, prop, value in [(1, "top", "10px"), (2, "opacity", "0.5"),
                              (2, "vertical-align", "middle"), (2, "font-family", "serif")]:
            self.reference[i][prop] = value
            with self.assertRaises(ValueError):
                self.row()
            del self.reference[i][prop]
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "case.html"
            path.write_text("<br clear=all>", encoding="utf-8")
            br, = reftest.source(path, path.parent)["nodes"]
            self.assertEqual(br["attrs"]["clear"], "all")
        self.tree.append(br)
        self.css.append(dict(clear="both", display="inline"))
        self.reference.append(dict(display="inline"))
        with self.assertRaises(ValueError):
            self.row()


if __name__ == "__main__":
    unittest.main()
