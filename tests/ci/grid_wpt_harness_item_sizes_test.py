"""Live item size changes are inputs; WPT track assertions never reach layout."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import boxes, harness, protocol

PAGE = """
<style>
#grid {display:grid; grid:auto / auto; width:30px; height:40px}
#item {background:cyan}
#content {width:91px; height:83px}
.min {min-height:calc(100% + 20px); min-width:calc(100% + 25px)}
.size {height:calc(50% - 3px); width:calc(0% + 10px)}
.other {height:calc(2px + 40%)}
</style>
<div id="log"></div>
<div id="grid"><div id="item"><div id="content"></div></div></div>
<script>
"use strict";
const cs = getComputedStyle(document.getElementById("grid"));
const item = document.getElementById("item");
function check(name, size) {
  item.className = name;
  test(function() {
    assert_equals(cs.gridTemplateColumns, size + "px", "grid-template-columns");
  }, name + " - columns");
  test(function() {
    assert_equals(cs.gridTemplateRows, size + "px", "grid-template-rows");
  }, name + " - rows");
}
check("auto", 99);
check("other min size", 58);
check("auto", 99);
</script>
"""


class ItemSizeHarnessTest(unittest.TestCase):
    def translate(self, source=PAGE):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "grid-definition" / "grid-minimum-contribution-with-percentages.html"
            path.parent.mkdir()
            path.write_text(source, encoding="utf-8")
            self.assertTrue(harness.matches(path))
            return harness.cases(path)

    def test_each_read_replays_class_changes_in_order(self):
        rows = self.translate()
        self.assertEqual([r["property"] for r in rows],
                         ["grid-template-columns", "grid-template-rows"] * 3)
        self.assertEqual([r["phases"] for r in rows], [1, 1, 2, 2, 3, 3])
        self.assertEqual([r["expected"] for r in rows[::2]], [["99px"], ["58px"], ["99px"]])
        self.assertEqual(rows[2]["line"], PAGE.splitlines().index('check("other min size", 58);') + 1)
        self.assertEqual(rows[-1]["context"], dict(width=30, height=40))
        self.assertEqual(rows[-1]["children"], [dict(min_content=91, max_content=91, line_height=83)])
        self.assertEqual(rows[-1]["to"].split("\x1e"), [";",
                         "min-height:calc(100% + 20px);min-width:calc(100% + 25px);"
                         "height:calc(2px + 40%);width:calc(0% + 10px)", ";"])

    def test_expectations_do_not_influence_native_requests(self):
        def inputs(source):
            return [protocol.request(i, r) for i, r in enumerate(self.translate(source))]
        self.assertEqual(inputs(PAGE), inputs(PAGE.replace("58", "347")))
        self.assertNotEqual(inputs(PAGE), inputs(PAGE.replace("25px", "30px")))
        self.assertNotEqual(inputs(PAGE), inputs(PAGE.replace("83px", "43px")))

    def test_unreviewed_script_or_layout_fails_closed(self):
        for old, new in (("cs.gridTemplateRows", "cs.width"), ("item.className", "item.foo"),
                         ("</script>", "alert();</script>"), ("91px", "auto"),
                         ("0% + 10px", "0% + 10em"), ("height:calc(2px", "margin:calc(2px"),
                         ('id="item"', 'id="item" class="min"')):
            with self.subTest(new=new):
                error, = self.translate(PAGE.replace(old, new))
                self.assertEqual(error["kind"], "unsupported")

    def test_calculated_geometry_sizes_remain_native(self):
        style = {"width": "calc(0% + 3px)", "min-width": "calc(50% - 7px)",
                 "max-height": "calc(8px + 25%)"}
        result = boxes.dimensions(style)
        self.assertEqual(result, {"declarations": "min-width:calc(50% - 7px);"
                                  "width:calc(0% + 3px);max-height:calc(8px + 25%)"})
        for unsupported in ({"width": "calc(50% + 1em)"}, {"width": "calc(1 + 1px)"},
                            dict(style, **{"box-sizing": "border-box", "padding-left": "2px"})):
            with self.assertRaises(ValueError):
                boxes.dimensions(unsupported)


if __name__ == "__main__":
    unittest.main()
