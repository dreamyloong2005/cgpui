"""Proof that the reftest gate compares native paint, not authored geometry."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
import grid_wpt
from grid_wpt_support import evaluate, inventory, protocol, reftest

HEADER = "<p>Pass if <strong>green</strong>.</p>"
TEST = '<link href="ref.html" rel="match">' + HEADER + "<div><div></div></div>"
REF = HEADER + "<div></div>"


def cascade(entries, browser):
    return [[{}, {}, {"display": "grid", "width": "30px", "position": "relative",
                      "top": "8px", "grid-template-rows": "10px"},
             {"background-color": "rgb(0, 128, 0)"}],
            [{}, {}, {"background-color": "rgb(0, 128, 0)", "width": "30px",
                      "height": "10px", "position": "relative", "top": "8px"}]]


class DiagramsTest(unittest.TestCase):
    def run_pair(self, source=TEST, reference=REF, styles=cascade):
        with tempfile.TemporaryDirectory() as folder:
            grid = Path(folder)
            names = ["case.html", "ref.html"]
            for name, body in zip(names, (source, reference)):
                (grid / name).write_text(body, encoding="utf-8")
            files = inventory.inventory(grid, names)
            with patch.object(reftest.cascade, "computed_styles", side_effect=styles):
                check, = grid_wpt.collect(grid, files, "reftest", "case.html", "cascade")
            return check

    def test_native_paint_and_shift(self):
        check = self.run_pair()
        self.assertEqual(check["kind"], "reftest")
        self.assertEqual(check["context"]["shift_y"], 8)
        self.assertIn("grid-template-rows:10px", check["declarations"])
        want = "0 8 30 10 0 128 0"
        red = "0 8 7 4 255 0 0"
        for paint, count in ((red + " " + want, 0), (want + " " + red, 28), ("", 300)):
            result = evaluate.compare(check, ("ok", paint), [])
            self.assertEqual(result["differing_pixels"], count)
            self.assertEqual(result["status"], "failed" if count else "passed")
        # No reference metadata can be transmitted to the native engine.
        wire = protocol.request(0, check)
        check["expected_rectangles"][0][2] = 700
        self.assertEqual(protocol.request(0, check), wire)

    def test_reference_cannot_be_blank(self):
        check = self.run_pair()
        check["expected_rectangles"][0][4:] = [255] * 3
        with self.assertRaises(ValueError):
            reftest.compare(check, "")

    def test_native_grid_pair_uses_two_distinct_queries(self):
        def pair(*args):
            actual = cascade(*args)[0]
            golden = [*actual[:2], dict(actual[2], width="25px"), actual[3]]
            return [actual, golden]
        check = self.run_pair(reference=HEADER + "<div><div></div></div>", styles=pair)
        self.assertEqual(check["reference_case"]["context"]["width"], 25)
        with patch.object(protocol, "run", return_value=[
                ("ok", "0 8 30 10 0 128 0"), ("ok", "0 8 25 10 0 128 0")]) as run:
            evaluate.evaluate([check])
            self.assertEqual(check["status"], "failed")
            self.assertEqual(check["differing_pixels"], 50)
            self.assertEqual(len(run.call_args[0][0]), 2)
        for references in ([], [("ok", "")], [("error", "no reference")]):
            self.assertEqual(evaluate.compare(check, ("ok", ""), references)["status"], "failed")
        def same(*args):
            return [cascade(*args)[0]] * 2
        self.assertEqual(self.run_pair(reference=TEST, styles=same)["status"], "unsupported")

    def test_comparison_is_strict(self):
        check = self.run_pair()
        for bad in ("0 0 100", "0 8 nan 10 0 128 0", "0 8 -1 10 0 0 0"):
            with self.assertRaises(ValueError):
                reftest.compare(check, bad)
        self.assertEqual(reftest.compare(check, "0.1 8 30 10 0 128 0")["status"], "passed")
        self.assertEqual(reftest.compare(check, "0.5 8 30 10 0 128 0")["status"], "unsupported")
        self.assertEqual(reftest.compare(check, "0.6 8 30 10 0 128 0")["differing_pixels"], 20)
        check["children"][0]["border_top"] = 1
        self.assertEqual(reftest.compare(check, "0.1 8 30 10 0 128 0")["status"], "unsupported")
        self.assertEqual(evaluate.compare(check, ("error", "no CGPUI result"), [])["status"], "failed")

    def test_scripts_and_unverified_assets_do_not_reach_cascade(self):
        def never(*_):
            self.fail("unsafe input reached cascade")
        for source in (TEST.replace("match", "mismatch"), TEST.replace("ref.html", "../outside.html"),
                       TEST + '<link rel="match" href="other.html">',
                       TEST + '<script>throw Error("do not run")</script>',
                       TEST.replace("<div>", '<div onload="bad()">'), TEST + "tail"):
            self.assertEqual(self.run_pair(source, styles=never)["status"], "unsupported")
        self.assertEqual(self.run_pair(reference=REF + "<script></script>", styles=never)["status"],
                         "unsupported")

    def test_paragraphs_must_match(self):
        for ref in (REF.replace("green", "red"), REF.replace(".", "!"),
                    REF.replace("strong", "em"), REF.replace("Pass if ", "")):
            self.assertEqual(self.run_pair(reference=ref)["status"], "unsupported")

    def test_unsupported_paint(self):
        for prop in ("opacity", "box-shadow", "::before", "transform", "background-image"):
            def styles(*args):
                result = cascade(*args)
                result[0][-1][prop] = "test"
                return result
            self.assertEqual(self.run_pair(styles=styles)["status"], "unsupported")


if __name__ == "__main__":
    unittest.main()
