"""Relational checks must inspect every DOM pair and every integer offset."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support.geometry import cases, compare
from flex_wpt_support.geometry_source import FlexFixture


def read(markup, program):
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "test.html"
        path.write_text(markup + "<script>" + program + "</script>", encoding="utf-8")
        return FlexFixture(path, path.parent).snapshots()[0]


class TestRelations(unittest.TestCase):
    def test_paired_bottom_edges_use_exact_comparisons(self):
        markup = '<div><div class="contentBox"></div><div class="marginBox"></div></div>'
        checks = """test(function(){var elements=document.querySelectorAll(".contentBox, .marginBox");
          for(var i=0;i<elements.length;i+=2){
            assert_equals(elements[i].getBoundingClientRect().bottom,elements[i+1].getBoundingClientRect().bottom);
          }},"bottom");"""
        styles = [{"display": "flex"}, {}, {}]
        row, = cases("pairs", read(markup * 2, checks), styles * 2)
        self.assertEqual(len(row["expected"]), 2)
        a = [[0, 0, 40, 20], [0, 5, 10, 15], [20, 10, 10, 10]]
        b = [[0, 0, 40, 20], [0, 5, 10, 15], [20, 10, 10, 10.1]]
        self.assertEqual(compare(row, [a, a])["status"], "passed")
        self.assertEqual(compare(row, [a, b])["status"], "failed")
        with self.assertRaises(ValueError):
            read(markup, checks + "assert_true(false);")

    def test_height_uses_tallest_child_not_just_first(self):
        markup = '<div id="a"><div></div><div></div></div><div id="b"></div>'
        checks = """function tallestItem(flexbox) {
          return Math.max(...Array.from(flexbox.children, item => item.getBoundingClientRect().height));}
          test(()=>{var flexbox=document.getElementById("a");
          assert_equals(flexbox.getBoundingClientRect().height,tallestItem(flexbox));},"tallest");
          test(()=>{assert_equals(document.getElementById("a").getBoundingClientRect().height,
                                 document.getElementById("b").getBoundingClientRect().height);},"control");"""
        flex = {"display": "flex"}
        row, = cases("tallest", read(markup, checks), [flex, {}, {}, flex])
        frames = [[[0, 0, 30, 20], [0, 0, 10, 15], [10, 0, 10, 20]], [[0, 0, 30, 20]]]
        self.assertEqual(compare(row, frames)["status"], "passed")
        frames[0][2][3] = 19
        frames[1][0][3] = 19
        self.assertEqual(len(compare(row, frames)["mismatches"]), 2)

    def test_async_order_uses_offsets_and_completes(self):
        markup = '<div><div id="a"></div><div id="b"></div></div>'
        checks = """var t=async_test();t.step(function () {
          assert_equals(document.getElementById("a").offsetTop,document.getElementById("b").offsetTop,"top");
          assert_equals((document.getElementById("b").offsetLeft >= document.getElementById("a").offsetLeft),
                        false,"before");});t.done();"""
        row, = cases("order", read(markup, checks), [{"display": "flex"}, {}, {"order": "-1"}])
        frames = [[[0, 0, 100, 10], [50, 0, 50, 10], [0, 0, 50, 10]]]
        self.assertEqual(compare(row, frames)["status"], "passed")
        frames[0][1][0] = 0
        self.assertEqual(compare(row, frames)["status"], "failed")
        with self.assertRaises((IndexError, ValueError)):
            read(markup, checks.removesuffix("t.done();"))


if __name__ == "__main__":
    unittest.main()
