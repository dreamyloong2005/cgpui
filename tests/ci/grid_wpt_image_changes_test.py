"""Extract only complete image-loading programs; retain independent references."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, image_changes, image_margin, inventory, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID
EXAMPLE = """<p>Picture.</p><div style="display:grid"><img id="target"></div>
<script>document.body.offsetTop;
document.getElementById('target').src = 'data:image/svg+xml;utf8,<svg width="18" height="20" xmlns="http://www.w3.org/2000/svg"><rect width="100%" height="100%" fill="green"></rect></svg>';
</script>"""


class ImageChangeTest(unittest.TestCase):
    def parse(self, html):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "grid-with-dynamic-img.html"
            path.write_text(html)
            return image_changes.source(path, Path(temp))

    def test_no_image_url_or_script_reaches_cascade(self):
        content = self.parse(EXAMPLE)
        self.assertNotIn("data:image", str(content))
        self.assertNotIn("offsetTop", str(content))
        self.assertTrue(content["image_change"])
        self.assertEqual(content["nodes"][-1]["image"], dict(image_width=18, image_height=20,
                                                           image_r=0, image_g=128, image_b=0))

    def test_reject_unexpected_programs_and_nonuniform_images(self):
        for key, replacement in (("offsetTop;", "offsetLeft;"), ("</script>", "remove();</script>"),
                                 ("<script>", '<script defer>'), ("<img", '<img src="other"'),
                                 ('id="target"', 'id="wrong"'), ("<img", '<img onload="bad()"'),
                                 ("green", "lime"), ("100%", "95%"), ("<rect", '<rect opacity="0.8"'),
                                 ("<svg", '<svg viewBox="0 0 25 50"'), ("<rect", "<text>Hi</text><rect"),
                                 ("<rect", '<image href="remote"/><rect'), ("</div>", "<img></div>")):
            with self.subTest(replacement=replacement), self.assertRaises(ValueError):
                self.parse(EXAMPLE.replace(key, replacement))

    @unittest.skipUnless((GRID / image_margin.NAME).exists(), "requires pinned WPT corpus")
    def test_margin_removal_requires_complete_program(self):
        html = (GRID / image_margin.NAME).read_text(encoding="utf8")
        with tempfile.TemporaryDirectory() as tmp:
            grid = Path(tmp)
            path = grid / image_margin.NAME
            path.parent.mkdir()
            for key, change in (("offsetTop", "offsetLeft"), ("marginBottom = ''", "marginBottom = '1px'"),
                                ("margin-bottom: 50px", "margin-bottom: 20px"), ("<rect", '<rect x="3"'),
                                ("</script>", "foo();</script>"), ("'target'", "'other'")):
                path.write_text(html.replace(key, change), encoding="utf8")
                with self.subTest(change=change), self.assertRaises(ValueError):
                    image_margin.source(path, grid)

    @unittest.skipUnless((GRID / image_margin.NAME).exists() and cascade.browser_path(),
                         "requires pinned WPT corpus and CSS cascade")
    def test_margin_reflow_observes_full_vector_bounds(self):
        name = image_margin.NAME
        files = inventory.inventory(GRID, [name, image_margin.REF])
        row, = reftest.collect(GRID, files, [name], cascade.browser_path())[name]
        target = row["reference_case"]
        self.assertNotEqual(protocol.request(0, row), protocol.request(0, target))
        self.assertEqual(row["children"][0]["initial_margin"], 50)
        self.assertNotIn("initial_margin", target["children"][0])
        value = "100 104 104 I 0 0 104 104"
        reference = [("ok", value)]
        self.assertEqual(reftest.compare(row, value, reference)["status"], "passed")
        for bad in ("", "100 104 105 I 0 0 104 104", value.replace("I 0", "I 1"),
                    "100 104 104 I 0 0 0 0", value + " I 0 0 104 104"):
            with self.subTest(bad=bad):
                self.assertEqual(reftest.compare(row, bad, reference)["status"], "failed")

    @unittest.skipUnless((GRID / "img-src-changes.html").exists() and cascade.browser_path(),
                         "requires pinned WPT corpus and CSS cascade")
    def test_real_loads_preserve_underlay_and_sizes(self):
        names = sorted(image_changes.NAMES)
        ref = "grid-items/grid-auto-margin-and-replaced-item-001-ref.html"
        files = inventory.inventory(GRID, [*names, ref])
        rows = reftest.collect(GRID, files, names, cascade.browser_path())
        for name in names:
            row, = rows[name]
            self.assertEqual(row["property"], "image-src", row)
        centered, = rows["grid-items/grid-auto-margin-and-replaced-item-001.html"]
        red, inner = centered["children"]
        self.assertTrue(red["absolute"] and red["viewport_cb"])
        self.assertEqual((red["z"], red["fill_r"], red["left"], red["right"]), (-1, 255, 0, 0))
        self.assertIn("max-height:100%", inner["children"][0]["declarations"])
        self.assertIn("margin-left:auto", inner["declarations"])
        self.assertEqual(centered["expected_rectangles"], [[342, 0, 100, 100, 0, 128, 0]])
        self.assertEqual(reftest.compare(centered, "342 0 100 100 255 0 0 343 0 99 100 0 128 0")["status"],
                         "failed")
        png, = rows["img-src-changes.html"]
        self.assertEqual((png["children"][0]["height_percent"], png["children"][0]["image_height"]), (100, 100))
        svg, = rows["grid-with-dynamic-img.html"]
        self.assertEqual(svg["children"][0]["children"][0]["image_width"], 100)


if __name__ == "__main__":
    unittest.main()
