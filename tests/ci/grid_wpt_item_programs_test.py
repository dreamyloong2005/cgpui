"""Ordinary Grid items: verify both source programs and independent controls."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, images, inventory, protocol, reftest
from grid_wpt_support import item_frames as frames, item_mutations as mutation, item_resizes as resize

GRID = corpus.CACHE / "upstream" / corpus.GRID
WRITING = [f"grid-items/grid-item-{edge}s-and-writing-modes-001.html" for edge in ("padding", "margin")]
GENERATED = "grid-items/grid-item-replaced-content-url-004.html"


def text(box):
    return "".join(chr(box[f"text_char_{i}"]) for i in range(64) if f"text_char_{i}" in box)


class ItemPrograms(unittest.TestCase):
    def test_generated_item_ownership(self):
        source = ROOT / "scripts/dev/grid_wpt_support"
        module = (source / "generated_images.py").read_text(encoding="utf-8")
        self.assertIn("def attach_pair(", module)
        self.assertLessEqual(len(module.splitlines()), 45)
        self.assertNotIn("::before", (source / "images.py").read_text(encoding="utf-8"))

    def test_only_bare_image_content_can_generate_two_items(self):
        a, b = [f'url("https://wpt.invalid/image{i}")' for i in range(2)]
        css = (".grid { display:grid } .grid::before { content: "+a+"; } .grid::after { content: "+b+"; }")
        node = dict(tag="div", parent=-1, attrs={"class": "grid"}, text="", line=2)
        for modified in (css, css.replace("content:", "padding: 3px; content:", 1), css.replace(a, b)):
            doc = dict(nodes=[node], css=modified, images={a: dict(image_width=10), b: dict(image_width=20)})
            style = dict(display="grid")
            for key, url in zip(("::before", "::after"), (a, b), strict=True):
                style[key] = dict(content=url, display="block", width="auto", height="auto", align="baseline")
            if modified != css:
                with self.assertRaises(ValueError):
                    images.attach(doc, [style])
            else:
                images.attach(doc, [style])
                self.assertEqual([n["image"]["image_width"] for n in doc["nodes"][1:]], [10, 20])

    def test_script_and_reference_signatures_are_required(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            for name in (*mutation._DIGEST, *resize.DIGEST):
                with self.subTest(name=name), self.assertRaisesRegex(ValueError, "unreviewed"):
                    p = root / name
                    p.parent.mkdir(parents=True, exist_ok=True)
                    p.write_text("<script>document.body.offsetTop</script>", encoding="utf-8")
                    (mutation._read if name in mutation._DIGEST else resize.source)(root, name)
            with self.assertRaisesRegex(ValueError, "reference"):
                mutation.pair(root, mutation.MERGE, mutation.BLOCK_REF)

    def test_no_vacuous_empty_paint_match(self):
        def box(pre):
            return dict(kind="reftest", property="item-space", underlying="\t", to="\n",
                        context=dict(width=784, pre=pre), children=[dict(width=30, height_percent=100)])
        row = box(True) | dict(reference_case=box(False))
        data = "0 0 784 0 0 0 30 0 :" + "0 "*16 + "|"
        self.assertEqual(reftest.compare(row, data, [("ok", data)])["status"], "passed")
        for bad in ("", "|", data.split("|")[0], data.replace("30", "30.01"), data+"0 0 1 1 0 0 0",
                    data.replace("0 0 30 0 ", ""), data.replace(":0", ":1")):
            with self.subTest(bad=bad):
                self.assertEqual(reftest.compare(row, bad, [("ok", bad)])["status"], "failed")
        for target in ([], [("error", data)], [("ok", "")]):
            self.assertEqual(reftest.compare(row, data, target)["status"], "failed")
        self.assertEqual(reftest.compare(dict(row, reference_case=box(True)), data, [("ok", data)])["status"], "failed")

    @unittest.skipUnless((GRID / mutation.MERGE).exists(), "requires pinned WPT")
    def test_anonymous_text_nodes_are_not_premerged_or_pretrimmed(self):
        names = sorted(mutation.NAMES)
        files = inventory.inventory(GRID, names+[mutation.BLOCK_REF, mutation.GRID_REF, *mutation.SIMPLE.values()])
        data = reftest.collect(GRID, files, names, None)
        plain, = data[mutation.ANON]
        self.assertEqual(plain["to"].strip(), "anonymous item")
        self.assertNotEqual(plain["to"], plain["to"].strip())
        self.assertEqual(plain["reference_case"]["underlying"], "block")
        reveal, = data[mutation.REVEAL]
        self.assertEqual(reveal["underlying"], "reveal-span")
        self.assertEqual(reveal["reference_case"]["underlying"], "static-span")
        self.assertEqual(reveal["to"][:reveal["context"]["split"]], "\n  line one ")
        self.assertTrue(reveal["children"][1]["absolute"])
        merge, = data[mutation.MERGE]
        a, span, b = merge["children"]
        self.assertEqual((text(a), span, text(b)), ("two ", dict(remove_span=True), "words"))
        self.assertEqual(text(merge["reference_case"]["children"][0]), "two words")
        svg, = data[mutation.SVG]
        image, label = svg["children"]
        self.assertIn("points='100,10 40,180 190,60 10,60 160,180'", image["declarations"])
        self.assertEqual((image["svg_height"], image["space_before"], svg["to"]), (190, 3, "\n  \n"))
        self.assertEqual(text(label), "Test passes if it doesn't crash.")
        script, = data[mutation.SCRIPT]
        self.assertEqual((script["underlying"], script["to"]), ("replace-script", "\n\n"))
        for row in (svg, script):
            ref = row["reference_case"]
            self.assertEqual((ref["underlying"], ref["context"]["fill_r"]), ("block", 128))
            self.assertEqual(text(row["children"][-1]), text(ref["children"][0]))
            self.assertNotEqual(protocol.request(0, row), protocol.request(0, ref))


@unittest.skipUnless((GRID / frames.SPACE).exists() and cascade.browser_path(), "requires WPT and CSS cascade")
class ItemDiagrams(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        names = sorted(frames.NAMES | set(resize.DIGEST) | set(WRITING) | {GENERATED})
        refs = [n.replace(".html", "-ref.html") for n in [frames.SPACE, frames.OUTLINE, GENERATED, *WRITING]]
        cls.rows = reftest.collect(GRID, inventory.inventory(GRID, names+refs), names, cascade.browser_path())

    def test_generated_images_are_not_reference_blocks(self):
        row, = self.rows[GENERATED]
        self.assertIn("grid-template-columns:auto auto", row["declarations"])
        self.assertIn("grid-template-columns:60px 60px", row["reference_case"]["declarations"])
        self.assertEqual([b["image_width"] for b in row["children"]], [60, 60])
        self.assertFalse(any("image_width" in b for b in row["reference_case"]["children"]))

    def test_resize_before_and_after(self):
        for name in resize.DIGEST:
            row, = self.rows[name]
            ref = row["reference_case"]
            self.assertEqual((row["property"], ref["property"]), ("item-resize", "item-block"))
            self.assertEqual((ref["context"]["width"], ref["context"]["height"]), (100, 100))
            self.assertNotIn("height", row["context"])
            self.assertNotEqual(protocol.request(0, row), protocol.request(0, ref))
            if name in (resize.MARGIN, resize.CHANGE):
                self.assertEqual(row["context"]["after"], 100)
                self.assertEqual(row["context"]["before"], 200 if name == resize.MARGIN else 0)
            else:
                self.assertNotIn("after", row["context"])
        box, = self.rows[resize.CHANGE][0]["children"]
        self.assertEqual((box["word_0"], box["word_1"], box["atom_space"]), (100, 50, True))
        margin, = self.rows[resize.MARGIN][0]["children"]
        self.assertEqual((text(margin), margin["declarations"].count("50%")), ("FAIL", 4))

    def test_outer_outline_percentage_descendant_and_pre(self):
        row, = self.rows[frames.OUTLINE]
        self.assertEqual(row["expected_rectangles"][1][:4], [7, 7, 122, 1])
        self.assertEqual(len(row["expected_rectangles"]), 5)
        self.assertEqual(row["context"]["padding_left"], 10)
        self.assertTrue(self.rows[frames.ABSOLUTE][0]["context"]["absolute"])
        parent, leaf, peer = self.rows[frames.MINIMUM][0]["children"]
        self.assertEqual((parent["min_height"], leaf["height_percent"], peer["height"]), (100, 100, 100))
        blank, = self.rows[frames.SPACE]
        self.assertEqual((blank["context"]["pre"], blank["reference_case"]["context"]["pre"]), (True, False))
        self.assertEqual((blank["underlying"], blank["to"]), ("\n\n    ", " \t\n  "))

    def test_separate_block_reference_for_each_writing_mode(self):
        for name, x1, x2, y1, y2 in [(WRITING[0], 16, 81, 4, 69), (WRITING[1], 17, 58, 5, 54)]:
            rows = self.rows[name]
            self.assertEqual([r["stack_tile"] for r in rows], list(range(6)))
            self.assertEqual([r["children"][0]["rtl_word"] for r in rows], [False]*3+[True]*3)
            actual = [r["expected_rectangles"][-1] for r in rows]
            self.assertEqual([rect[:2] for rect in actual],
                             [[x1, y1], [x2, y1], [x1, y1], [x2, y1], [x2, y2], [x1, y2]])
            self.assertTrue(all(rect[2:] == [15, 15, 0, 0, 0] for rect in actual))


if __name__ == "__main__":
    unittest.main()
