"""Quirks viewport floors must preserve margins and independently painted text."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import lanes_quirks as quirks, reftest


def request(lanes):
    doc = {"background-color": "rgb(4, 8, 12)", "margin-top": "1px", "margin-bottom": "2px",
           "margin-left": "3px", "margin-right": "4px"}
    body = {"display": "grid-lanes" if lanes else "grid", "background-color": "rgb(3, 5, 7)",
            "margin-top": "5px", "margin-bottom": "6px", "margin-left": "7px", "margin-right": "8px"}
    styles = [{"wrapper": [doc, body], "margin-top": "16px", "margin-bottom": "16px"}]
    return quirks._request(dict(text="A.", line=1), styles, lanes)


class QuirksBodyTest(unittest.TestCase):
    def test_quick_source_requires_auto_body_size_and_true_quirks_doctype(self):
        content = """<!doctype quirks><style>
            html {margin: 1px; padding: 0px; background-color: orange;}
            body {display: grid; margin: 2px; padding: 0px; background-color: blue;}
        </style><p>X.</p>"""
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "sample.html"
            path.write_text(content)
            self.assertEqual(quirks.source(path, path.parent)["nodes"][0]["text"], "X.")
            for key, change in (("quirks", "html"), ("2px", "2"), ("1px", "1px; height: 10px"),
                                ("display: grid", "display: inline-grid"), ("<p>", '<p hidden>')):
                with self.subTest(change=change), self.assertRaises(ValueError):
                    path.write_text(content.replace(key, change))
                    quirks.source(path, path.parent)

    def test_margin_floor_not_definite_height_and_colored_root_canvas(self):
        for lanes in (True, False):
            case = request(lanes)
            ctx = case["context"]
            self.assertNotIn("height", ctx)
            self.assertEqual([ctx[k] for k in ("shift_x", "shift_y", "width", "min_height")],
                             [10, 6, 778, 586])
            self.assertEqual(case["backdrop"], [[0, 0, 800, 600, 4, 8, 12]])
            self.assertEqual(case["children"][0]["text_char_1"], ord("."))
            self.assertEqual(case["children"][0]["margin_bottom"], 16)
            self.assertEqual("grid_profile" in ctx, lanes)

    def test_matching_bad_native_fill_or_missing_glyph_is_not_a_pass(self):
        case = request(True) | dict(reference_case=request(False))
        trace = "10 6 778 586 3 5 7 G 412e 1 11 20 1 1 0 0 0 ff"
        self.assertEqual(reftest.compare(case, trace, [("ok", trace)])["status"], "passed")
        for bad in (trace.split(" G ")[0], trace.replace("586", "585"), trace.replace("778", "bad"),
                    trace.replace("412e", "41"), trace.replace("10 6", "10 7")):
            self.assertEqual(reftest.compare(case, bad, [("ok", bad)])["status"], "failed")


if __name__ == "__main__":
    unittest.main()
