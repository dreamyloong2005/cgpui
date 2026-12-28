"""Geometry mutation, native text, strict relational and selector checks."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support.geometry import cases, compare, _replay
from flex_wpt_support.geometry_source import FlexFixture
from flex_wpt_support.geometry_text import text_fields
from flex_wpt_support.protocol import requests


def read(page):
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "page.html"
        path.write_text(page, encoding="utf-8")
        return FlexFixture(path, path.parent).snapshots()


class FlexMutations(unittest.TestCase):
    def test_before_and_after_are_separate_inputs(self):
        sources = read("""<div id="target" data-expected-width=200></div>
            <script>document.body.offsetTop;
            document.getElementById("target").style.width = "200px"; checkLayout("#target");</script>""")
        before, after = sources
        self.assertNotIn("style_changes", before["nodes"][0])
        self.assertEqual(after["nodes"][0]["style_changes"], [("width", "200px")])
        styles = [[{"display": "flex", "selected": True, "width": value}] for value in ("100px", "200px")]
        case, = _replay("page", sources, styles)
        command, = requests(case)
        self.assertTrue(command.startswith("relayout "))
        self.assertIn("width 100.0", command)
        self.assertIn("width 200.0", command)
        with self.assertRaisesRegex(ValueError, "mutation not represented"):
            _replay("page", sources, styles[:1] * 2)

    def test_unknown_js_and_additional_assertions_rejected(self):
        script = """document.getElementById("t").style.width = "200px";
                    checkLayout("#t"); assert_true(false);"""
        with self.assertRaisesRegex(ValueError, "dynamic"):
            read('<div id="t"></div><script>' + script + '</script>')
        with self.assertRaises(ValueError):
            read("<script>test(function(){assert_true(true);});</script>")

    def test_cssom_display_uses_ua_not_blockified_browser_result(self):
        source = dict(nodes=[
            dict(parent=-1, line=10, tag="div", text="", attrs={}),
            dict(parent=0, line=11, tag="img", text="", attrs={"data-expected-display": "block"},
                 image={"image_width": 20, "image_height": 20})], selector=".root", css="")
        row, = cases("page", source, [{"display": "flex", "selected": True}, {}])
        self.assertEqual(row["kind"], "css")
        self.assertEqual([bytes.fromhex(x).decode() for x in row["request"].split()[4:]],
                         ["display:flex", "display:inline;"])

    def test_exact_edge_is_not_check_layout_tolerance(self):
        source, = read("""<div id=flex><div id=last></div></div><script>
          test(function() {for(let i=0;i<3;i++) {const width=(40+i/10)+'px';
          flex.style.width=width;
          assert_equals(last.getBoundingClientRect().right,flex.getBoundingClientRect().right,width);
          }},'edge');</script>""")
        rows = cases("edge", source, [{"display": "flex", "width": "40px"}, {}])
        self.assertEqual([r["boxes"][0]["width"] for r in rows], [40, 40.1, 40.2])
        self.assertEqual(rows[2]["before"], rows[1]["boxes"])
        self.assertEqual(compare(rows[0], [[[0, 0, 40, 10], [35, 0, 5, 5]]])["status"], "passed")
        self.assertEqual(compare(rows[0], [[[0, 0, 40, 10], [35, 0, 5.01, 5]]])["status"], "failed")

    def test_hard_break_preserves_text_width_and_native_preorder(self):
        source, = read("""<div><div data-expected-height=20>x<br>yyy</div></div>
          <script>checkLayout('div > div')</script>""")
        row, = cases("page", source, [{"display": "flex"},
            {"selected": True, "font-family": "Ahem", "font-size": "10px"}, {"display": "inline"}])
        self.assertEqual(row["counts"], [2])
        text = row["boxes"][0]["children"][0]
        self.assertEqual([text["word_" + str(i)] for i in range(3)], [10, -2, 30])
        self.assertEqual(text["max_content"], 30)
        self.assertNotIn("height", text)

    def test_native_labels_send_characters_not_expected_dimensions(self):
        fields = text_fields({"text": "Hi", "default_family": "Times New Roman"}, {})
        self.assertEqual(fields["text_char_0"], ord("H"))
        self.assertEqual(fields["text_family_0"], ord("T"))
        self.assertNotIn("width", fields)
        self.assertNotIn("max_content", fields)


if __name__ == "__main__":
    unittest.main()
