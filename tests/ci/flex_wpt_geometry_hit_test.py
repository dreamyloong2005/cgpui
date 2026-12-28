"""Native hit testing is a separate measurement, not a predicted paint order."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import evaluate
from flex_wpt_support.corpus import CACHE
from flex_wpt_support.geometry import cases, collect
from flex_wpt_support.geometry_source import FlexFixture
from flex_wpt_support.protocol import requests
from grid_wpt_support.cascade import browser_path


def page(markup):
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "test.html"
        path.write_text(markup, encoding="utf-8")
        return FlexFixture(path, path.parent).snapshots()[0]


class HitTargets(unittest.TestCase):
    def test_overlapping_children_send_point_not_target(self):
        markup = """<div id="box"><div id="a"></div><div id="b"></div></div>
            <script>test(function(t){const container=document.querySelector('#box');
            const x=container.offsetLeft + 15;const y=container.offsetTop + 5;
            var element=document.elementFromPoint(x,y);
            assert_equals(element.nodeName,'DIV');assert_equals(element.id,'TARGET');},"order");</script>"""
        styles = [{"display": "flex"}, {"order": "1"}, {"margin-left": "-5px", "position": "relative"}]
        a, = cases("hit", page(markup.replace("TARGET", "a")), styles)
        b, = cases("hit", page(markup.replace("TARGET", "b")), styles)
        self.assertEqual(requests(a), requests(b))
        self.assertTrue(requests(a)[0].startswith("hit 15 5 "))
        self.assertTrue(a["box"]["children"][1]["positioned"])
        self.assertEqual(evaluate.compare(a, [("ok", "1")])["status"], "passed")
        self.assertEqual(evaluate.compare(b, [("ok", "1")])["status"], "failed")
        self.assertEqual(evaluate.compare(b, [("ok", "-1")])["status"], "failed")
        with self.assertRaisesRegex(ValueError, "additional hit assertions"):
            page(markup + "<script>assert_true(false);</script>")

    def test_anonymous_content_retargets_on_hit_only(self):
        source = page("""<div id="root">X</div><script>
            test(function(t){const target=document.getElementById('root');
            assert_equals(target, document.elementFromPoint(30,10));},'anonymous');</script>""")
        row, = cases("anonymous", source, [{"display": "flex", "font-size": "10px", "font-family": "Ahem"}])
        self.assertTrue(requests(row)[0].startswith("hit 22.0 2.0 "))
        self.assertEqual(evaluate.compare(row, [("ok", "1")])["status"], "passed")
        self.assertEqual(evaluate.compare(row, [("ok", "-1")])["status"], "failed")
        self.assertEqual(row["box"]["children"][0]["word_0"], 10)

    def test_native_controls_and_all_hit_programs_if_fetched(self):
        root, browser = CACHE / "upstream/css/css-flexbox", browser_path()
        if not root.is_dir() or not browser:
            self.skipTest("requires pinned corpus and CSS cascade browser")
        targets = sorted(path.name for path in root.glob("hittest-*.html"))
        self.assertEqual(len(targets), 5)
        checkbox = "checkbox-percentage-width-in-flex.html"
        radio = "radiobutton-min-size.html"
        rows = collect(root, targets + [checkbox, radio], browser)
        for name in targets:
            row, = rows[name]
            self.assertEqual(row["kind"], "hit")
            self.assertTrue(requests(row)[0].startswith("hit "))
        a, = rows[checkbox]
        self.assertEqual(len(a["expected"]), 4)
        self.assertIn("checkbox_em", requests(a)[0])
        b, = rows[radio]
        self.assertEqual(len(b["boxes"]), 2)
        self.assertTrue(all("radio_em" in command for command in requests(b)))


if __name__ == "__main__":
    unittest.main()
