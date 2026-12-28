"""Baseline content and baseline self alignment are independent native requests."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import baseline_panels, cascade, corpus, inventory, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID


class BaselinePanels(unittest.TestCase):
    def test_keep_only_verified_authored_last_baseline(self):
        css = ".lb { align-content:last baseline; place-self:self-end; }"
        node = dict(tag="span", attrs={"class": "lb pbe"})
        doc = dict(css=css, nodes=[node])
        style = {"align-self": "self-end", "justify-self": "self-end"}
        actual, = baseline_panels._styles(doc, [style])
        self.assertEqual(actual["align-content"], "last baseline")
        self.assertNotIn("align-content", style)
        for change in (css+css, css+".lb{align-content:start}", css.replace("place-self", "align-self")):
            with self.assertRaises(ValueError):
                baseline_panels._styles(doc | dict(css=change), [style])
        for delta in ({"align-self": "stretch"}, {"align-content": "baseline"}, {"justify-self": "start"}):
            with self.assertRaises(ValueError):
                baseline_panels._styles(doc, [style | delta])

    def test_span_sources_keep_logical_edges_and_hard_breaks(self):
        style = {"writing-mode": "vertical-rl", "text-orientation": "sideways", "line-height": "20px",
                 "font-family": "Ahem", "font-size": "20px", "align-self": "self-start",
                 "background-color": "rgb(192, 192, 192)", "background-clip": "content-box",
                 "align-content": "baseline", "margin-left": "3px", "padding-left": "7px"}
        node = dict(text="X\0Z")
        box = baseline_panels._span(node, style, {}, False, False)
        self.assertEqual(box["margin_left"], 3)
        self.assertEqual(box["padding_left"], 7)
        self.assertNotIn("padding_right", box)
        self.assertEqual((box["hard_lines"], box["content_fill_r"]), (2, 192))
        self.assertIn("align-content:baseline", box["declarations"])
        for delta in ({"display": "inline-block"}, {"transform": "none"}, {"line-height": "12px"},
                      {"visibility": "hidden"}, {"align-content": "end"}):
            with self.assertRaises(ValueError):
                baseline_panels._span(node, style | delta, {}, False, False)

    def test_clipped_column_compare_has_no_tolerance(self):
        target = dict(kind="reftest", property="baseline-columns", underlying="separate")
        row = target | dict(underlying="continuous", reference_case=target)
        data = "3.2 1 44 20 0 255 0"
        self.assertEqual(reftest.compare(row, data, [("ok", data)])["status"], "passed")
        for mutation in ("", data+" "+data, data.replace("3.2", "3.200001"), data.replace("255", "254")):
            self.assertEqual(reftest.compare(row, mutation, [("ok", data)])["status"], "failed")
        self.assertEqual(reftest.compare(row, data, [("error", data)])["status"], "failed")

    @unittest.skipUnless((GRID/"alignment").exists() and cascade.browser_path(),
                         "requires pinned WPT corpus and CSS cascade")
    def test_all_native_baseline_panels_and_references(self):
        names = sorted(p.relative_to(GRID).as_posix() for p in (GRID/"alignment").glob("grid-item-*baseline-00?.html"))
        refs = [n.replace(".html", "-ref.html") for n in names]
        data = reftest.collect(GRID, inventory.inventory(GRID, names+refs), names, cascade.browser_path())
        self.assertEqual([len(data[n]) for n in names], [36]*4 + [30]*3 + [1, 24])
        for rows in data.values():
            for row in rows:
                self.assertEqual(row["kind"], "reftest")
                self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))
        self.assertIn("align-content:last baseline", data[names[0]][6]["children"][0]["declarations"])
        self.assertIn("align-self:last baseline", data[names[0]][6]["reference_case"]["children"][0]["declarations"])
        self.assertEqual(len(data[names[7]][0]["children"]), 1)
        self.assertEqual(len(data[names[7]][0]["reference_case"]["children"]), 2)
        self.assertEqual(data[names[8]][0]["reference_case"]["property"], "baseline-inline")


if __name__ == "__main__":
    unittest.main()
