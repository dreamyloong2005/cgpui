"""WebDriver actions must complete, even if a reftest might snapshot earlier."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import inventory, model_stale, protocol, reftest
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"


def glyph(word, x):
    return f"G {word.encode().hex()} 1 {x} 5 1 1 0 0 0 ff"


class StaleGridTest(unittest.TestCase):
    def row(self, editing):
        common = dict(kind="reftest", property="model-stale", underlying="Test",
                      declarations="display:grid", context={"plaintext": editing})
        return dict(common, to="\t" * (1 if editing else 8) + "X", reference_case=dict(common, to=""))

    def test_missing_event_or_reference_fails_even_for_equal_glyphs(self):
        row = self.row(False)
        label = glyph("Test", 4)
        ref = [("ok", "|" + label)]
        trace = "+" + "tT" * 8 + "xX"
        compare = lambda prefix: reftest.compare(row, prefix + "|" + label, ref)["status"]
        self.assertEqual(compare(trace), "passed")
        for bad in ("", trace[1:], trace[:-1], trace.replace("tT", "Tt"), trace + "xX"):
            self.assertEqual(compare(bad), "failed")
        self.assertEqual(reftest.compare(row, trace + "|" + label)["status"], "failed")

    def test_document_edit_is_visible_and_not_silently_dropped(self):
        row = self.row(True)
        label = glyph("Test", 4)
        ref = [("ok", "|" + label)]
        trace = "D-FtTxiX|"
        result = reftest.compare(row, trace + glyph("XTest", 3), ref)
        self.assertEqual(result["status"], "failed")
        self.assertEqual(result["differing_pixels"], 2)
        for bad in (trace, trace.replace("-", ""), trace.replace("i", ""), trace.replace("F", "")):
            self.assertEqual(reftest.compare(row, bad + label, ref)["status"], "failed")

    @unittest.skipUnless(GRID.is_dir(), "requires pinned WPT checkout")
    def test_reviewed_sources_and_independent_references(self):
        names = list(model_stale.SOURCES)
        files = inventory.inventory(GRID, names + [name.replace("grid-model/", "grid-model/reference/")
                                                   .replace(".html", "-ref.html") for name in names])
        rows = reftest.collect(GRID, files, names, None)
        for i, name in enumerate(names):
            row, = rows[name]
            self.assertEqual(row["kind"], "reftest", row)
            self.assertEqual(row["to"], "\t" * (1 if i else 8) + "X")
            self.assertEqual(row["context"]["plaintext"], bool(i))
            self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))
            ref = row["reference"]
            with tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp)
                (root / ref).parent.mkdir(parents=True)
                for changed in (name, ref):
                    for path in (name, ref):
                        content = (GRID / path).read_bytes()
                        (root / path).write_bytes(content + (b" " if path == changed else b""))
                    with self.assertRaisesRegex(ValueError, "unreviewed"):
                        model_stale.pair(root, name, ref)
