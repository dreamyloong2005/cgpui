"""Mixed-run paragraph reftests: selectors, paint accounting, and independent inputs."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import first_text, glyph_paint, inventory, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
NAME = "grid-model/grid-first-line-003.html"
REF = "reference/grid-text-green-margin-no-collapse-ref.html"
SAMPLE = """<!DOCTYPE html><style>
    .g { display: inline-grid; color:red }
    .g::first-line {color: blue}
    body::first-letter {color: red}
    p::first-line {color:green}
    </style><div class="g"><p>
        The <strong>first    line</strong>,  only.
    </p></div>"""
TARGET = """<!DOCTYPE html><style>p {float:left;color:green}</style>
    <p><span>T</span>he <strong>first line</strong>, only.</p>"""


def pair(test=SAMPLE, reference=TARGET):
    with tempfile.TemporaryDirectory() as tmp:
        grid = Path(tmp)
        for name, contents in ((NAME, test), (REF, reference)):
            (grid / name).parent.mkdir()
            (grid / name).write_text(contents, encoding="utf8")
        return first_text.pair(grid, NAME, REF)


class FirstTextTest(unittest.TestCase):
    def test_cascade_retains_pseudo_sources_and_regular_color(self):
        row = pair()
        b = row["context"]
        self.assertEqual(row["declarations"], "display:inline-grid")
        self.assertEqual((b["grid_line_b"], b["body_letter_r"], b["paragraph_line_g"], b["ink_r"]),
                         (255, 255, 128, 255))
        self.assertFalse(b["nested"] or b["body_grid"])
        self.assertEqual((b["margin_top"], b["margin_bottom"]), (16, 16))
        other = pair(SAMPLE.replace(".g::", ".unmatched::"))
        self.assertNotIn("grid_line_b", other["context"])
        self.assertNotIn("paragraph_line_g", row["reference_case"]["context"])

    def test_ordinary_whitespace_and_word_fragments(self):
        row = pair()
        runs = row["children"]
        self.assertEqual(runs, row["reference_case"]["children"])
        self.assertEqual([r["space"] for r in runs], [False, False, True, True, False, True])
        self.assertEqual([r["bold"] for r in runs], [False, False, True, True, False, False])
        self.assertEqual(glyph_paint._words(row), dict.fromkeys([b"T", b"he", b"first", b"line", b",", b"only."], 1))
        other = pair(SAMPLE.replace("first    line", "firstline"))
        self.assertNotEqual(glyph_paint._words(row), glyph_paint._words(other))
        self.assertNotEqual(protocol.request(0, row), protocol.request(0, other))

    def test_no_data_from_reference_can_affect_test(self):
        row = pair()
        for target in [TARGET.replace("green", "blue"), TARGET.replace("only.", "changed."),
                       TARGET.replace("</style>", "span{color:red}</style>"),
                       TARGET.replace("<strong>first line</strong>", "first line")]:
            with self.subTest(target=target):
                changed = pair(reference=target)
                self.assertEqual(protocol.request(0, row), protocol.request(0, changed))
                self.assertNotEqual(protocol.request(0, row["reference_case"]),
                                    protocol.request(0, changed["reference_case"]))

    def test_strict_context_no_scripts_extras_or_unhandled_styles(self):
        for bad in [SAMPLE + s for s in ("<div></div>", "!", "<script>document.body.remove()</script>")] + [
                SAMPLE.replace("inline-grid", "flex"), SAMPLE.replace("<p>", '<p onclick="x()">'),
                SAMPLE.replace("color: blue", "color:#00f"),
                SAMPLE.replace("color:green", "color:green;padding:1px"),
                SAMPLE.replace("The", "(The"), SAMPLE.replace("The", "Ä"),
                SAMPLE.replace("p::first-line", "div > p::first-line")]:
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                pair(bad)
        with self.assertRaises(ValueError):
            pair(reference=TARGET.replace("float:left", ""))

    @unittest.skipUnless(GRID.is_dir(), "requires pinned WPT cache")
    def test_pinned_grid_and_inline_grid_pairs(self):
        names = [f"grid-model/grid-{prefix}{pseudo}-{i:03}.html"
                 for prefix in ("", "inline-")
                 for pseudo, count in [("first-line", 3), ("first-letter", 3), ("margins-no-collapse", 1)]
                 for i in range(1, count + 1)]
        files = inventory.inventory(GRID, names + [REF, "reference/grid-first-letter-green-margin-no-collapse-ref.html"])
        rows = reftest.collect(GRID, files, names, None)
        for name in names:
            row, = rows[name]
            self.assertEqual(row["property"], "first-text-grid", row)
            target = row["reference_case"]
            self.assertEqual(target["property"], "first-text-float")
            self.assertEqual(glyph_paint._words(row), glyph_paint._words(target))
            self.assertEqual(row["context"]["body_grid"], "margins" in name)
            if name.endswith("first-letter-003.html"):
                self.assertEqual(row["context"]["paragraph_letter_g"], 128)
                self.assertEqual(target["children"][0]["inline_g"], 128)
                self.assertNotIn("inline_g", row["children"][0])
        mismatch, = rows["grid-model/grid-inline-first-letter-001.html"]
        self.assertNotIn("grid_letter_r", mismatch["context"])


if __name__ == "__main__":
    unittest.main()
