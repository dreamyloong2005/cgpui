"""Native line comparisons preserve the authored viewport and mutation."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import flow_button_percent as button, flow_inline_document as inline
from flex_wpt_support import flow_inline_resize as resize, flow_quirks_body as quirks


class DocumentLine(unittest.TestCase):
    def test_retained_width_requires_an_initial_layout_and_no_extra_statements(self):
        script = ('function test() {let container = document.getElementById("here");'
                  'container.offsetTop; container.style.width = "400px";}')
        doc = SimpleNamespace(panel=dict(nodes=[dict(parent=-1, attrs={"id": "here"})]),
                              scripts=[script], document_attrs={"body": {"onload": "test()"}})
        final = resize.change(doc)
        self.assertNotIn("style_changes", doc.panel["nodes"][0])
        self.assertEqual(final["nodes"][0]["style_changes"], [["width", "400px"]])
        for bad in [script.replace("container.offsetTop;", ""), script + "test();"]:
            doc.scripts = [bad]
            with self.assertRaises(ValueError):
                resize.change(doc)

    def test_nested_baseline_shift_is_detected_even_with_the_same_input_bounds(self):
        box, word, atom = [0, 0, 784, 200], [0, 91, 32, 20], [32, 0, 150, 200]
        frames = [[box, word.copy(), atom, atom, atom, atom], [box, word, atom, atom, atom]]
        self.assertEqual(inline.compare({}, frames)["status"], "passed")
        frames[0][1][1] += .5
        self.assertEqual(inline.compare({}, frames)["status"], "failed")

    def test_quirks_minimum_and_control_come_from_their_own_authored_margins(self):
        with TemporaryDirectory() as tmp, patch.object(quirks, "label", return_value=dict(text_em=16)):
            root = Path(tmp)
            base = ('<!doctype quirks><style>html { margin:2px 5px 7px 9px; padding:0px; background-color:green;}'
                    'body {display:block; margin: 1px 2px 3px 4px; padding:0px; background-color:yellow;}</style>'
                    'One line')
            (root / "ref.html").write_text(base, encoding="utf-8")
            (root / "test.html").write_text(base.replace("block", "flex").replace("7px", "8px"), encoding="utf-8")
            case = quirks.read(root / "test.html", [], root / "ref.html", None)
        self.assertEqual(case["boxes"][0]["min_height"], 586)
        self.assertEqual(case["expected"][-1][3], 587)

    def test_missing_button_sheet_is_not_substituted_and_real_percentage_must_resolve(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            file = root / "page.html"
            file.write_text('<link rel="stylesheet" href="resources/flexbox.css">', encoding="utf-8")
            self.assertEqual(button.Page(file, root).missing, "resources/flexbox.css")
            (root / "resources").mkdir()
            (root / "resources/flexbox.css").write_text(".flexbox { display:flex }", encoding="utf-8")
            with self.assertRaises(ValueError):
                button.Page(file, root)
        outer, anon, child = [0, 0, 200, 100], [8, 3, 184, 94], [8, 3, 200, 94]
        trees = [[outer, outer, outer, anon, child.copy()], [outer, outer, anon, child]]
        self.assertEqual(button.compare({}, trees)["status"], "passed")
        trees[0][-1][3] = 0
        self.assertEqual(button.compare({}, trees)["status"], "failed")
