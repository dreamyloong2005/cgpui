"""Grid-model controls must retain their own text, edges and box trees."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, protocol, reftest
from grid_wpt_support import model_blocks as blocks, model_button as button
from grid_wpt_support import model_display as display, model_empty as empty

GRID = corpus.CACHE / "upstream" / corpus.GRID


class ModelInputs(unittest.TestCase):
    def test_unreviewed_table_and_button_are_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for module in (button, display):
                for name in module._DIGEST:
                    (root/name).parent.mkdir(parents=True, exist_ok=True)
                    (root/name).write_text("<div>different text</div>", encoding="utf-8")
                    with self.subTest(name=name), self.assertRaisesRegex(ValueError, "unreviewed"):
                        module._source(root, name)

    def test_empty_frame_is_not_blank_and_needs_a_baseline(self):
        context = dict(width=23, height=45, fill_r=1, fill_g=2, fill_b=3)
        target = dict(property="model-empty", kind="reftest", context=context, underlying="inline")
        row = dict(target, declarations="display:inline-grid", reference_case=target)
        data = "23 45 45|0 0 23 45 1 2 3"
        self.assertEqual(reftest.compare(row, data, [("ok", data)])["status"], "passed")
        for bad in ("", "23 45 45|", data.replace("45|", "44|"), data.replace("45|", "nan|"),
                    data.replace("23", "22"), data+" 0 0 23 45 1 2 3"):
            with self.subTest(bad=bad):
                self.assertEqual(reftest.compare(row, bad, [("ok", bad)])["status"], "failed")
        self.assertEqual(reftest.compare(row, data, [("error", data)])["status"], "failed")

    def test_button_requires_ink_and_matching_frame(self):
        target = dict(kind="reftest", property="model-button", underlying="text")
        row = dict(target, reference_case=target, underlying="span")
        for data, ref in (("", ""), ("10 20|", "10 20|"), ("nan 20|", "nan 20|"),
                          ("11 20|G", "10 20|G"), ("10 20|G", "10 20|G")):
            with self.subTest(data=data):
                self.assertEqual(reftest.compare(row, data, [("ok", ref)])["status"], "failed")


@unittest.skipUnless((GRID / display.BLOCK).exists() and cascade.browser_path(), "requires WPT and CSS cascade")
class ModelDiagrams(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        names = sorted(blocks.NAMES | set(display.NAMES) | {button.NAME, empty.NAME})
        refs = [n.replace("grid-model/display", "reference/display").replace(".html", "-ref.html") for n in names]
        files = inventory.inventory(GRID, names+refs)
        cls.rows = reftest.collect(GRID, files, names, cascade.browser_path())

    def test_distinct_queries_for_all_cases(self):
        self.assertEqual(sum(map(len, self.rows.values())), 10)
        for name, rows in self.rows.items():
            for row in rows:
                with self.subTest(name=name):
                    self.assertEqual(row["kind"], "reftest")
                    self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))

    def test_padding_preserves_percentage_and_block_basis(self):
        row, = self.rows[blocks.PADDING]
        frame = row["context"]
        self.assertEqual((frame["width"], frame["height"], row["underlying"]), (400, 300, "vertical-rl"))
        self.assertEqual(frame["declarations"].count("10%"), 4)
        self.assertEqual(row["reference_case"]["context"]["declarations"].count("30px"), 4)

    def test_margin_and_float_controls_retain_their_contents(self):
        row, = self.rows[blocks.MARGINS]
        self.assertEqual([b["margin_top"] for b in row["children"]], [16, 20, 16])
        self.assertEqual(row["declarations"], "display:grid")
        self.assertEqual(row["reference_case"]["declarations"], "")
        row, = self.rows[blocks.FLOATS]
        control = row["reference_case"]
        self.assertEqual([b["lines"] for b in row["children"] if "lines" in b], [4, 0, 0, 0])
        self.assertEqual([b["lines"] for b in control["children"] if "lines" in b], [4, 4, 0, 0])
        self.assertEqual(sum(b.get("ink_g") == 255 for b in control["children"]), 4)

    def test_table_underlay_and_independent_control(self):
        for name in display.NAMES:
            row, = self.rows[name]
            ref = row["reference_case"]
            self.assertTrue(row["children"][0]["absolute"])
            self.assertEqual(row["children"][2]["fill_r"], 255)
            self.assertEqual(ref["children"][2]["fill_r"], 0)
            self.assertEqual([b.get("height") for b in ref["children"][2:6]], [None, None, 30, 30])
            self.assertEqual(sum(bool(b.get("paint_label")) for b in row["children"]), 8+(name == display.INLINE))
            self.assertFalse(ref["declarations"])

    def test_button_scope_and_empty_roles(self):
        row, = self.rows[button.NAME]
        self.assertEqual(row["context"]["grid_letter_r"], 255)
        self.assertNotIn("grid_letter_r", row["reference_case"]["context"])
        self.assertEqual(row["children"][0]["text_char_0"], ord("F"))
        self.assertEqual([p["underlying"] for p in self.rows[empty.NAME]],
                         ["left", "right", "absolute", "inline"])


if __name__ == "__main__":
    unittest.main()
