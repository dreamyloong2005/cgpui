"""Require complete JS consumption and compare geometry before and after a live mutation."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support.geometry import _replay, compare
from flex_wpt_support.protocol import requests
from flex_wpt_geometry_mutations_test import read


class FlexEvents(unittest.TestCase):
    def test_domrect_loop_keeps_every_coordinate_and_check_layout(self):
        page = """<!doctype html><div class=root><div id=target data-offset-x=7></div></div>
          <script>var absolute=document.getElementById('target');
            var beforePosition=absolute.getBoundingClientRect();
            document.querySelector('.root').style.height='91px';
            var afterPosition=absolute.getBoundingClientRect();
            for (key in beforePosition) {
              test(function() { assert_equals(beforePosition[key],afterPosition[key]); }, 'position of ' + key);
            }
            checkLayout('.root');</script>"""
        styles = [[dict(display="flex", selected=True, position="relative", height=value),
                   dict(position="absolute", left="7px")] for value in ("90px", "91px")]
        check, rect = _replay("rect", read(page), styles)
        self.assertEqual(check["expected"][0]["value"], 7)
        self.assertEqual(len(rect["expected"]), 8)
        self.assertTrue(all(c.startswith("relayout ") for c in requests(rect)))
        frames = [[[0, 0, 20, 90], [7, 4, 10, 8]], [[0, 0, 20, 91], [7, 4, 10, 8]]]
        self.assertEqual(compare(rect, frames)["status"], "passed")
        frames[1][1][0] += .125
        self.assertEqual([m["left"]["metric"] for m in compare(rect, frames)["mismatches"]], ["x", "right", "left"])
        with self.assertRaises(ValueError):
            read(page.replace("</script>", "assert_true(false);</script>"))

    def test_display_none_still_has_a_cssom_target(self):
        page = """<!doctype html><div id=root><div><div id=x data-expected-height=0></div></div></div>
          <script>window.onload=function(){document.body.offsetHeight;
            document.getElementById("x").style.display="none";checkLayout("#root");};</script>"""
        styles = [[dict(display="flex", selected=True), {}, dict(position="absolute", display=d)]
                  for d in ("block", "none")]
        row, = _replay("hide", read(page), styles)
        self.assertEqual(row["counts"], [3])
        self.assertEqual(row["expected"][0]["index"], 2)
        self.assertIn("no_box 1", requests(row)[0])
        with self.assertRaisesRegex(ValueError, "display role"):
            read(page.replace('="none"', '="grid"'))

    def test_trailing_space_mutation_transported_to_text_shaper(self):
        page = """<!doctype html><div id=root><div data-expected-height=25>XX<span id=s></span></div></div>
          <script>document.body.offsetHeight;document.getElementById("s").innerText=" ";
          checkLayout("#root");</script>"""
        styles = [dict(display="flex", selected=True), {"font-family": "Arial"}, dict(display="inline")]
        row, = _replay("text", read(page), [styles, styles])
        self.assertFalse(row["before"][0]["children"][0]["text_trailing_space"])
        self.assertTrue(row["boxes"][0]["children"][0]["text_trailing_space"])
        with self.assertRaisesRegex(ValueError, "mixed text"):
            _replay("text", read(page.replace('innerText=" "', 'innerText="new"')), [styles, styles])
