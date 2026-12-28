"""Strict extraction and ordered vector command comparison in SVG reftests."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, protocol, reftest, vector_images

GRID = corpus.CACHE / "upstream" / corpus.GRID
SVG = ('<svg xmlns="http://www.w3.org/2000/svg" height="20px" viewBox="0 0 50 100">'
       '<circle cx="50%" cy="50%" r="50%" fill="blue"/></svg>')
WRAPPERS = [[{}, {"line-height": "0px"}]]*2
SHEET = "<style>div { height: 40px; }</style>"


class VectorImagesTest(unittest.TestCase):
    def test_natural_zero_is_not_a_missing_extent(self):
        metric, shape = vector_images.vector(SVG)
        self.assertEqual(metric, dict(natural_height=20, view_width=50, view_height=100))
        other, drawing = vector_images.vector(SVG.replace("height=", 'width="0px" height='))
        self.assertEqual(other, dict(metric, natural_width=0))
        self.assertEqual(shape, drawing)
        for change in ("red", "blue\" onload=\"x()", "url(x)", "currentColor"):
            with self.assertRaises(ValueError):
                vector_images.vector(SVG.replace("blue", change))

    def test_reject_loop_variants_and_external_content(self):
        markup = (SHEET + "<div><img></div>"*4 +
                  "<script>var url = 'data:image/svg+xml," + SVG + "'\n" + vector_images._ASSIGN + "</script>")
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "sample.html"
            path.write_text(markup)
            fixture = vector_images.source(path, path.parent)
            self.assertEqual(fixture["images"]["svg"], SVG)
            self.assertNotIn("www.w3.org/2000/svg", cascade.page([fixture]))
            for key, change in (("++i", "i+=2"), ("i = 0", "i = 1"), ("img.src =", "img.alt ="),
                                ("<img>", "<img src='x'>"), ("<script>", "<script defer>"),
                                ("</script>", "f();</script>"), ("<circle", "<text>extra</text><circle"),
                                ("height: 40px", "content:url(logo.png)")):
                path.write_text(markup.replace(key, change))
                with self.subTest(change=change), self.assertRaises(ValueError):
                    vector_images.source(path, path.parent)

    def test_inline_svg_must_have_no_intrinsic_dimensions_or_descendants(self):
        markup = SHEET+"<div><svg></svg></div>"*4
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)/"panel.html"
            path.write_text(markup)
            doc = vector_images.source(path, path.parent)
            self.assertTrue(doc["nodes"][1]["empty_svg"])
            for bad in ('<svg width="50">', '<svg viewBox="0 0 1 1">', "<svg><circle/>", "<svg>text"):
                path.write_text(markup.replace("<svg>", bad))
                with self.assertRaises(ValueError):
                    vector_images.source(path, path.parent)

    def pairs(self, width="40px", target=SVG):
        frame = {"line-height": "0px", "vertical-align": "top", "width": "40px", "height": "32px",
                 "selected": True, "background-color": "rgb(1, 2, 3)"}
        frame.update({k: "1px" for k in vector_images._MARGINS})
        nodes = [dict(line=1), {}]*4
        test = [dict(frame, display="inline-grid"), vector_images._BASE | {"justify-self": "stretch"}]*4
        ref = [dict(frame, display="inline-block"), dict(vector_images._BASE, width=width)]*4
        return vector_images.requests(nodes, test, nodes, ref, "ref.html", SVG, target, WRAPPERS)

    def test_independent_reference_and_complete_paint(self):
        row = self.pairs()[0]
        other = self.pairs("41px")[0]
        self.assertEqual(protocol.request(0, row), protocol.request(0, other))
        valid = "0 0 40 32 1 2 3 I 0 0 40 80"
        self.assertEqual(reftest.compare(row, valid)["status"], "passed")
        self.assertEqual(reftest.compare(other, valid)["status"], "failed")
        for data in ("", "I 0 0 40 80", valid.replace(" 3 ", " 4 "), valid.replace("80", "79"),
                     valid + " 0 0 1 1 2 3 4", valid.replace("80", "NaN")):
            with self.subTest(data=data):
                self.assertEqual(reftest.compare(row, data)["status"], "failed")
        with self.assertRaisesRegex(ValueError, "different vector drawing"):
            self.pairs(target=SVG.replace("50 100", "51 100"))

    @unittest.skipUnless((GRID / "alignment").is_dir() and cascade.browser_path(),
                         "requires pinned WPT corpus and CSS cascade")
    def test_scripted_stretch_matrix(self):
        names = [f"alignment/grid-item-{prefix}aspect-ratio-stretch-{n}.html"
                 for prefix, indices in (("", range(1, 5)), ("no-", range(1, 7))) for n in indices]
        files = inventory.inventory(GRID, names + [n.replace(".html", "-ref.html") for n in names])
        rows = reftest.collect(GRID, files, names, cascade.browser_path())
        for name in names:
            self.assertEqual([r["property"] for r in rows[name]], ["vector-image"]*4, rows[name])
        self.assertEqual(rows[names[0]][2]["vector_reference"]["viewport"], [0, 0, 350, 700])
        self.assertEqual(rows[names[4]][3]["vector_reference"]["viewport"], [0, 0, 300, 150])
        self.assertNotIn("natural_width", rows[names[4]][3]["children"][0])
        self.assertEqual(rows[names[5]][2]["vector_reference"]["viewport"], [0, 0, 350, 150])
        self.assertEqual(rows[names[-1]][3]["children"][0]["natural_height"], 0)


if __name__ == "__main__":
    unittest.main()
