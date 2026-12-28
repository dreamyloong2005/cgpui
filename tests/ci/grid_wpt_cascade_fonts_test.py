"""The browser supplies a CSS family string, never glyph geometry."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import cascade, cascade_fonts, diagram, glyph_paint, protocol


def fixture():
    return dict(check_wrapper=True, css=".code {font-family:monospace}", selector="*", nodes=[
        dict(tag="div", attrs={}, parent=-1, text="4"),
        dict(tag="div", attrs={"class": "code"}, parent=-1, text="A"),
    ])


class CascadeFonts(unittest.TestCase):
    def test_native_protocol_preserves_ua_family(self):
        f = fixture()
        styles = [[{}, {"font-family": "monospace"}]]
        self.assertEqual(cascade_fonts.attach([f], ['"字体 Example"', styles]), styles)
        items = []
        for node, css in zip(f["nodes"], styles[0], strict=True):
            box = glyph_paint.label(node["text"], css)
            diagram.decorate(node, css, box, False)
            items.append(box)
        self.assertEqual(items[0]["default_family"], "字体 Example")
        self.assertNotIn("default_family", items[1])
        self.assertTrue(items[1]["monospace"])
        data = protocol.request(0, dict(kind="reftest", children=items))
        self.assertIn("default_family " + protocol.encode("字体 Example"), data)
        self.assertEqual(data.count("default_family"), 1)

    def test_containment_labels_preserve_ua_family(self):
        box = glyph_paint.label("Lorem ipsum", {"default_family": "Noto Sans SC"})
        self.assertEqual(box["default_family"], "Noto Sans SC")

    def test_no_fallback_list_or_stale_family(self):
        f = fixture()
        for family in ('"A", serif', "", 'x\0y', "A"*257):
            with self.assertRaises(ValueError):
                cascade_fonts.attach([f], [family, [[{}, {}]]])
        cascade_fonts.attach([f], ["serif", [[{}, {}]]])
        cascade_fonts.attach([f], ["serif", [[{"font-family": "monospace"}, {}]]])
        self.assertNotIn("default_family", f["nodes"][0])

    @unittest.skipUnless(cascade.browser_path(), "requires Chromium")
    def test_real_cssom_ua_default(self):
        f = fixture()
        actual, = cascade.computed_styles([f], cascade.browser_path())
        self.assertNotIn("font-family", actual[0])
        self.assertTrue(f["nodes"][0]["default_family"])
        self.assertNotIn("default_family", f["nodes"][1])
        self.assertEqual(actual[1]["font-family"], "monospace")


if __name__ == "__main__":
    unittest.main()
