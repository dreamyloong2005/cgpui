"""Clipping, Quirks percentage and anonymous Grid text adapter checks."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, external_hosts, inventory, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID


def node(parent=-1, tag="div", text=""):
    return dict(parent=parent, tag=tag, text=text, attrs={}, line=1)


class ExternalHostsTest(unittest.TestCase):
    def setUp(self):
        self.frame = {"width": "100px", "height": "100px", "overflow-x": "hidden", "overflow-y": "hidden",
                      "background-color": "rgb(0, 128, 0)", "selected": True}
        self.grid = {"display": "grid", "position": "relative", "left": "-20px", "selected": True}
        self.leaf = {"width": "200px", "height": "200%", "background-color": "rgb(255, 0, 0)", "selected": True}
        self.nodes = [node(), node(0), node(1)]

    def clip(self, **kwargs):
        styles = [getattr(self, k) | kwargs.get(k, {}) for k in ("frame", "grid", "leaf")]
        return external_hosts.clip(self.nodes, styles, 0)

    def test_clip_preserves_all_boxes_and_positioning(self):
        row = self.clip()
        self.assertTrue(row["context"]["hidden"])
        self.assertEqual(row["context"]["fill_g"], 128)
        grid, leaf = protocol.flatten(row["children"])
        self.assertEqual((grid["left"], grid["template"], grid["child_count"]), (-20, "display:grid", 1))
        self.assertEqual((leaf["height_percent"], leaf["fill_r"]), (200, 255))
        row["expected_rectangles"] = [[0, 0, 100, 100, 0, 128, 0]]
        green = "0 0 100 100 0 128 0"
        self.assertEqual(reftest.compare(row, green)["status"], "passed")
        self.assertEqual(reftest.compare(row, green + " 0 0 1 1 255 0 0")["differing_pixels"], 1)
        self.assertNotEqual(protocol.request(0, row), protocol.request(0, self.clip(grid={"left": "-19px"})))

    def test_reject_unsupported_clipping_context(self):
        for delta in ({"frame": {"overflow-x": "visible"}}, {"grid": {"::before": {}}},
                      {"leaf": {"height": "20px"}}, {"leaf": {"position": "absolute"}}):
            with self.subTest(delta=delta), self.assertRaises(ValueError):
                self.clip(**delta)
        self.nodes[-1]["parent"] = 0
        with self.assertRaises(ValueError):
            self.clip()

    def lines(self, html):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "ref.html"
            path.write_text(html, encoding="utf8")
            return external_hosts.source(path, Path(folder))["nodes"]

    def split(self, words, span=None):
        grid = dict(node(text="One \nTwo"), offsets=[5])
        styles = [{"display": "grid", "selected": True}, {"position": "absolute", "selected": True} | (span or {})]
        return external_hosts.split([grid, node(0, "span")], styles, 0, self.lines("<p>Caption</p>" + words),
                                    [{}, {"display": "inline", "selected": True}], 1, external_hosts.BREAK, False)

    def test_anonymous_runs_preserve_text_and_empty_separator(self):
        row = self.split("One<br>\nTwo")
        first, separator, second = row["children"]
        self.assertTrue(separator["absolute"] and separator["viewport_cb"])
        self.assertEqual((first["declarations"], second["declarations"]), ("One \n", "Two"))
        other = self.split("One<br>\nThree")
        self.assertEqual(protocol.request(0, row), protocol.request(0, other))
        self.assertNotEqual(protocol.request(0, row["reference_case"]), protocol.request(0, other["reference_case"]))
        self.assertEqual(reftest.compare(row, "", [("ok", "")])["status"], "failed")

    def test_do_not_drop_reference_content(self):
        for tail in ("<script>foo()</script>", "<br>More", " words", "<span></span>", "<style>p{color:red}</style>"):
            with self.subTest(tail=tail), self.assertRaises(ValueError):
                self.split("One<br>\nTwo" + tail)
        with self.assertRaises(ValueError):
            self.split("One<br>\nTwo", {"::after": {}})

    @unittest.skipUnless((GRID / external_hosts.BREAK).is_file() and cascade.browser_path(),
                         "requires pinned WPT references and CSS cascade")
    def test_pinned_external_hosts(self):
        names = ["grid-item-percentage-quirk-001.html", "grid-item-percentage-quirk-002.html",
                 "grid-items/anonymous-grid-item-001.html"]
        rows = reftest.collect(GRID, inventory.inventory(GRID, names), names, cascade.browser_path())
        a, b, c = [rows[name][0] for name in names]
        self.assertEqual([a["property"], b["property"], c["property"]],
                         ["external-clip", "external-clip", "external-split"])
        self.assertTrue(a["children"][0]["children"][0]["image_canvas"])
        self.assertEqual(b["children"][0]["children"][0]["width"], 200)
        self.assertEqual(c["reference_case"]["property"], "external-break")


if __name__ == "__main__":
    unittest.main()
