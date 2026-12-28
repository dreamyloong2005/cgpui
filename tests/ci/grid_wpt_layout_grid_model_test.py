"""Button and viewport size-only probes; no native positioning assertions."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, geometry, layout_grid_model as model, protocol
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


class GridModelTest(unittest.TestCase):
    def test_unreviewed_scripts_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            for name in model.DIGESTS:
                path = Path(tmp) / name
                path.parent.mkdir(exist_ok=True)
                path.write_text('<button><script>alert(1)</script></button>')
                result, = geometry.collect(Path(tmp), [name], object())[name]
                self.assertEqual(result["kind"], "unsupported")
                self.assertIn("unreviewed", result["reason"])

    def test_positioning_and_decorations_are_not_approximated(self):
        node = dict(parent=0, attrs={"data-expected-width": "99", "data-expected-height": "20"})
        nodes = [dict(parent=-1, attrs={}), node]
        grid = {"display": "grid", "grid-template-columns": "90px", "position": "fixed", "selected": True}
        wrapper = dict(width="300px", height="400px")
        for outside, inside in ((wrapper, dict(grid, top="0px")), (dict(wrapper, position="relative"), grid),
                                (wrapper, dict(grid, **{"padding-left": "10px"}))):
            with self.assertRaises(ValueError):
                model._viewport(nodes, [outside, inside])
        for text in ("", "item\n1", "item\u3000A", "x"*49):
            with self.assertRaises(ValueError):
                model.label(text, {})

    @unittest.skipUnless((GRID / model.BUTTON).exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_button_stretches_native_labels_and_shrink_wrap_uses_external_available_width(self):
        document = geometry.collect(GRID, model.DIGESTS, cascade.browser_path())
        button, = document[model.BUTTON]
        self.assertEqual([c["index"] for c in button["checks"]], [1, 2])
        self.assertIn("grid-template-columns:100px 200px", button["declarations"])
        for i, child in enumerate(button["children"], 1):
            self.assertEqual(child["text_char_5"], ord(str(i)))
            self.assertEqual((child["padding_left"], child["padding_right"]), (1, 1))
            self.assertNotIn("width", child)
        normal, absolute, fixed, floated = document[model.SHRINK]
        self.assertEqual(normal["context"], {"width": 600})
        self.assertEqual(absolute["context"], {"available_width": 800})
        self.assertEqual(fixed["context"], absolute["context"])
        self.assertEqual(floated["context"], {"available_width": 600})
        for row in (button, normal, absolute, fixed, floated):
            before = protocol.request(0, row)
            for check in row["checks"]:
                check.update(authored="123", value=123)
            self.assertEqual(protocol.request(0, row), before)
            row["declarations"] = row["declarations"].replace("200px", "199px")
            self.assertNotEqual(protocol.request(0, row), before)


if __name__ == "__main__":
    unittest.main()
