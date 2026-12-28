"""Exercise authored Grid Lanes crash inputs and fail-closed dispatch."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
import grid_wpt
from grid_wpt_support import crashtests, inventory, protocol
from grid_wpt_support.corpus import CACHE


class LaneCrashTest(unittest.TestCase):
    def parse(self, source):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            name = "grid-lanes/case-crash.html"
            (root / name).parent.mkdir()
            (root / name).write_text(source, encoding="utf-8")
            row, = crashtests.collect(root, [name], None)[name]
            return row

    def test_preserve_repeat_and_trailing_fixed_columns(self):
        source = """
            <div style="display:grid-lanes;
                grid-template-columns:repeat(2, 50px) repeat(auto-fit, auto) 100px"></div>"""
        row = self.parse(source)
        self.assertEqual((row["kind"], row["line"], row["children"]), ("crash", 2, []))
        self.assertEqual(row["expected"], ["no crash"])
        self.assertEqual(row["declarations"],
                         "grid-template-columns:repeat(2, 50px) repeat(auto-fit, auto) 100px")
        self.assertEqual(row["context"], dict(width=784, grid_profile=1, lane_rows=False,
                                              lane_intrinsic=False))
        data = protocol.request(0, row)
        self.assertEqual(data, protocol.request(0, dict(row, expected=["different"])))
        self.assertNotEqual(data, protocol.request(0, self.parse(source.replace("50px", "60px"))))

    def test_rows_keep_indefinite_height_distinct_from_zero(self):
        tracks = "grid-template-rows:repeat(auto-fill, minmax(20px, 30px) auto)"
        source = f'<style>#lanes {{display:grid-lanes;{tracks}}}</style>\n<div id="lanes"></div>'
        row = self.parse(source)
        self.assertEqual(row["property"], "grid-template-rows")
        self.assertEqual(row["declarations"], tracks)
        self.assertEqual(row["context"], dict(width=784, grid_profile=1, lane_rows=True,
                                              lane_intrinsic=True))
        fixed = self.parse(source.replace("<div ", '<div style="height:0px; width:34px" '))
        self.assertEqual(fixed["context"], dict(width=34, height=0, grid_profile=1,
                                                lane_rows=True, lane_intrinsic=False))

    def test_reject_dynamic_nonempty_and_unrepresented_inputs(self):
        div = '<div style="display:grid-lanes;grid-template-columns:repeat(auto-fit, auto)"></div>'
        for source in (div + div, div + "<script>document.body.offsetWidth</script>",
                       '<body onload="f()">' + div, "<style>body{width:10px}</style>" + div,
                       div.replace("</div>", "text</div>"), div.replace("</div>", "<div></div></div>"),
                       div.replace("style=", 'style="" style='), div.replace("grid-lanes", "grid"),
                       div.replace("auto-fit", "2"), div.replace("auto)", "var(--x))"),
                       div.replace("auto)", "5000px)"), div.replace("display:", "width:50%;display:"),
                       div.replace("display:", "grid-template-rows:auto;display:"),
                       div.replace("display:", "position:absolute;display:")):
            with self.subTest(source=source):
                self.assertEqual(self.parse(source)["kind"], "unsupported")

    @unittest.skipUnless((CACHE / "upstream/css/css-grid").is_dir(), "requires local WPT cache")
    def test_pinned_static_dynamic_and_harness_cases_use_distinct_hosts(self):
        base = CACHE / "upstream/css/css-grid"
        prefix = "grid-lanes/track-sizing/auto-repeat/"
        names = [prefix + "auto-repeat-no-children-crash.html"]
        names.extend(prefix + "intrinsic-auto-repeat/" + stem + "-crash.html"
                     for stem in ("column-auto-repeat-auto-no-items",
                                  "row-auto-repeat-auto-no-items", "repeat-auto-fit-auto"))
        dynamic = prefix + "column-auto-fit-no-items-crash.html"
        harness = "chrome-crash-001.html"
        files = inventory.inventory(base, [*names, dynamic, harness])
        rows = {c["file"]: c for c in grid_wpt.collect(base, files, "all", "*")}
        for name in names:
            self.assertEqual(rows[name]["kind"], "crash", name)
            self.assertEqual(rows[name]["context"]["grid_profile"], 1)
        self.assertEqual(rows[dynamic]["property"], "lane-auto-fit")
        self.assertEqual(len(rows[dynamic]["children"]), 6)
        self.assertTrue(rows[dynamic]["children"][-1]["remove_first"])
        self.assertEqual((rows[harness]["kind"], rows[harness]["property"]), ("relayout", "mutations"))


if __name__ == "__main__":
    unittest.main()
