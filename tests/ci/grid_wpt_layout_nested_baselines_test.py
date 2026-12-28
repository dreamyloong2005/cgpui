"""Nested intrinsic sizing must keep the original outer Grid and measured leaves."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, geometry, protocol
from grid_wpt_support.corpus import CACHE
from grid_wpt_support.fixtures import Fixture
from grid_wpt_support.layout_nested_baselines import NAME, InputDocument, Nested

GRID = CACHE / "upstream/css/css-grid"


class NestedBaselinesTest(unittest.TestCase):
    def test_only_reviewed_documents_may_use_empty_inputs(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "sample.html"
            path.write_text("<div><input></div>", encoding="utf8")
            with self.assertRaises(ValueError):
                Fixture(path, path.parent)
            self.assertEqual(InputDocument(path, path.parent).nodes[1]["tag"], "input")
            for attr in ("value='a'", "type='checkbox'", "size='40'"):
                path.write_text(f"<input {attr}>", encoding="utf8")
                with self.assertRaises(ValueError):
                    InputDocument(path, path.parent)

    def test_expected_width_never_enters_native_request(self):
        nodes = [dict(tag=tag, parent=i - 1, line=i + 1, text="",
                      attrs={"data-expected-width": "10"} if i >= 2 else {})
                 for i, tag in enumerate(("div", "div", "div", "input"))]
        styles = [{"display": "grid"}, {"width": "250px"},
                  {"display": "grid", "grid-template-columns": "auto",
                   "align-items": "baseline", "selected": True},
                  {"min-width": "0px", "padding-left": "17px", "border-left-width": "1px"}]
        case, = Nested(nodes, styles).cases()
        wrapper, inner, leaf = protocol.flatten(case["children"])
        self.assertEqual(wrapper["width"], 250)
        self.assertTrue(wrapper["block_grid_host"])
        self.assertIn("align-items:baseline", inner["template"])
        self.assertNotIn("width", inner)
        self.assertNotIn("width", leaf)
        self.assertTrue(leaf["text_input"])
        self.assertEqual(leaf["padding_left"], 18)
        nodes[-1]["attrs"]["data-expected-width"] = "99"
        changed, = Nested(nodes, styles).cases()
        self.assertNotEqual(changed["checks"], case["checks"])
        self.assertEqual(protocol.request(0, changed), protocol.request(0, case))
        styles[-1]["justify-self"] = "start"
        rejected, = Nested(nodes, styles).cases()
        self.assertEqual(rejected["kind"], "unsupported")

    @unittest.skipUnless(GRID.exists() and cascade.browser_path(), "requires WPT cache and CSS cascade")
    def test_upstream_measures_inner_grid_and_native_leaves(self):
        cases = geometry.collect(GRID, [NAME], cascade.browser_path())[NAME]
        self.assertEqual([row["kind"] for row in cases], ["geometry"] * 3)
        for row in cases:
            self.assertEqual([check["index"] for check in row["checks"]], [2, 3])
        label, block, control = [list(protocol.flatten(c["children"]))[-1] for c in cases]
        self.assertIn("text_char_0", label)
        self.assertIn("height", block)
        self.assertTrue(control["text_input"])


if __name__ == "__main__":
    unittest.main()
