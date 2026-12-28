"""Generated WPT fixtures: preserve the literal inputs, all assertions and every flush."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support.corpus import CACHE
from flex_wpt_support.geometry import _replay, cases
from flex_wpt_support.geometry_source import FlexFixture
from flex_wpt_support.protocol import requests

PIN = CACHE / "upstream/css/css-flexbox"


def parse(content):
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "page.html"
        path.write_text(content, encoding="utf-8")
        return FlexFixture(path, path.parent).snapshots()


class GeneratedGeometry(unittest.TestCase):
    def test_tail_removal_cannot_omit_a_sibling_or_assertion(self):
        html = """<div class="flex" data-expected-width="9">
          <div></div><div class="last"></div></div><script>
          document.body.offsetTop;var targets=document.getElementsByClassName("last");
          for(var i=targets.length - 1;i>=0;i--) {targets[i].remove();};
          checkLayout(".flex");</script>"""
        stages = parse(html)
        root = {"display": "flex", "selected": True}
        row, = _replay("tail", stages, [[root, {}, {}], [root, {}]])
        self.assertEqual(len(row["before"][0]["children"]), 2)
        self.assertEqual(row["counts"], [2])
        with self.assertRaisesRegex(ValueError, "last leaf"):
            parse(html.replace('class="last"></div>', 'class="last"></div><div></div>'))
        with self.assertRaisesRegex(ValueError, "additional"):
            parse(html.replace("</script>", "assert_true(false);</script>"))

    def test_restore_after_flush_is_still_a_mutation(self):
        stages = parse("""<div class="flex" data-expected-width="9"><div></div></div>
            <script>for(const flex of document.querySelectorAll(".flex")){
            flex.offsetWidth;flex.firstElementChild.style.width="11px";
            flex.offsetWidth;flex.firstElementChild.style.width="10px";}
            checkLayout(".flex");</script>""")
        self.assertEqual([s["nodes"][1].get("style_changes", [])[-1:] for s in stages],
                         [[], [("width", "11px")], [("width", "10px")]])
        styles = [[{"display": "flex", "selected": True}, {"width": f"{n}px"}] for n in (10, 11, 10)]
        row, = _replay("resize", stages, styles)
        self.assertEqual(row["before"], row["boxes"])
        self.assertEqual(row["during"][0][0]["children"][0]["width"], 11)
        command, = requests(row)
        self.assertLess(command.index("width 10.0"), command.index("width 11.0"))
        self.assertLess(command.index("width 11.0"), command.rindex("width 10.0"))

    @unittest.skipUnless(PIN.is_dir(), "requires pinned WPT")
    def test_all_generated_targets_present(self):
        for name, count in (("abspos/position-absolute-001", 240), ("abspos/position-absolute-012", 96),
                            ("abspos/position-absolute-013", 432), ("intrinsic-size/row-008", 33),
                            ("flex-basis-013", 20), ("flex-minimum-height-flex-items-031", 288),
                            ("box-sizing-001", 34)):
            with self.subTest(name=name):
                stage, = FlexFixture(PIN / (name + ".html"), PIN).snapshots()
                targets = [n for n in stage["nodes"] if any(k.startswith("data-") for k in n["attrs"])]
                self.assertEqual(len(targets), count)

    @unittest.skipUnless(PIN.is_dir(), "requires pinned WPT")
    def test_matrix_uses_data_not_filename_or_whole_file_hash(self):
        html = (PIN / "intrinsic-size/row-008.html").read_text(encoding="utf-8")

        def matrix(page):
            stage, = parse(page)
            return cases("matrix", stage, [{"display": "flex", "selected": True}
                if n["attrs"].get("class") == "min-width-flexbox" else {} for n in stage["nodes"]])

        a = matrix(html)
        b = matrix(html.replace("100, 300]", "100, 999]"))
        self.assertEqual(len({r["name"] for r in a}), 11)
        self.assertEqual(requests(a[0]), requests(b[0]))
        self.assertEqual(b[0]["expected"][0]["value"], 999)
        with self.assertRaisesRegex(ValueError, "unverified"):
            parse(html + "<script>assert_true(false);</script>")
        with self.assertRaisesRegex(ValueError, "selector"):
            parse(html.replace("checkLayout('.min-width-flexbox')", "checkLayout('div')"))

    @unittest.skipUnless(PIN.is_dir(), "requires pinned WPT")
    def test_extra_handler_invalidates_generated_page(self):
        html = (PIN / "flex-basis-013.html").read_text(encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "additional generator"):
            parse(html + '<body onload="checkLayout(\'.container\')"></body>')


if __name__ == "__main__":
    unittest.main()
