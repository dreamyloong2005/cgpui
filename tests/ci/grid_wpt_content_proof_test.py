"""Controls are new requests, never replacements for failed full-page reftests."""
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import content_proof as proof, evaluate, model_stale, protocol
from grid_wpt_support.corpus import CACHE


def glyph(word, x):
    return f"G {word.encode().hex()} {len(word)}" + "".join(
        f" {x + i} 5 1 1 0 0 0 ff" for i in range(len(word)))


def paragraph(row):
    labels = []
    for run in row["children"][:-1]:
        word = ""
        while (key := f"text_char_{len(word)}") in run:
            word += chr(run[key])
        labels.append(glyph(word, 8 + 16 * len(labels)))
    return " ".join(labels)


def diagram():
    return " ".join(f"{8 + i%2*50} {40 + i//2*25} 25 25 0 128 0" for i in range(8))


def original(row, name, actual, ref):
    result = evaluate.compare(row, ("ok", actual), [("ok", ref)])
    assert result["status"] == "failed" and result.get("differing_pixels")
    return dict(row, id=317, file=name, **result)


class ProofTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.grid = Path(temp.name) / "grid"
        self.grid.mkdir()

    def write(self, name, source):
        path = self.grid / name
        path.parent.mkdir(exist_ok=True, parents=True)
        path.write_bytes(source.encode())
        return sha256(path.read_bytes()).hexdigest()

    def verify(self, row, values):
        before = deepcopy(row)
        with patch.object(protocol, "run", return_value=[("ok", v) for v in values]):
            result = proof.verify(self.grid, [row])
        self.assertEqual(row, before)
        return result

    def test_subgrid_both_captions_all_paint_and_unchanged_sources(self):
        hashes = (self.write(proof.SUBGRID, "<p>Test.</p>"),
                  self.write(proof.SQUARE, "<p>Test and <strong>no red</strong>.</p>"))
        with patch.object(proof, "CAPTION_HASHES", hashes):
            row = proof._caption_pair(self.grid, "sans")
            a, b = paragraph(row), paragraph(row["reference_case"])
            block = " 8 40 100 100 0 128 0"
            full = block + " " + diagram()
            values = [a + full, b + block, a + block, b + full]
            failed = original(row, proof.SUBGRID, *values[:2])
            self.assertEqual(self.verify(failed, values)[317]["rule"], "reference-caption")
            self.assertEqual(self.verify(failed, values[:-1]), {})
            self.assertEqual(self.verify(failed, values[:-1] + [values[-1].replace(" ff", " aa", 1)]), {})
            self.assertEqual(self.verify(failed | dict(differing_pixels=999), values), {})
            self.assertEqual(self.verify(failed | dict(error="unknown"), values), {})
            self.assertEqual(self.verify(failed | dict(file="copy.html"), values), {})
            # Same pixels even if a green glyph has the wrong subpixel position.
            changed = [v.replace("8 40 25", "8.1 40 25") for v in values]
            self.assertEqual(self.verify(failed, changed), {})
            self.write(proof.SQUARE, "new control")
            self.assertEqual(self.verify(failed, values), {})

    def test_full_edit_and_glyph_trace_are_required(self):
        doc = '<p>Test</p><span style="display: grid" contenteditable=plaintext-only></span>'
        script = (r'keyPress("\t");keyPress("X");' "document.designMode = 'on';"
                  'document.execCommand("InsertHTML", false, "<div>");')
        hashes = self.write(proof.EDIT, doc + script), self.write(proof.STATIC, doc)
        with patch.dict(model_stale.SOURCES, {proof.EDIT: hashes}):
            row = model_stale.pair(self.grid, proof.EDIT, proof.STATIC)
            event, ref = "D-FtTxiX|" + glyph("XTest", 3), "|" + glyph("Test", 4)
            static = "|" + glyph("XTest", 3)
            failed = original(row, proof.EDIT, event, ref)
            self.assertEqual(self.verify(failed, [event, ref, static])[317]["rule"], "completed-input-caption")
            for bad in (event.replace("i", ""), event.replace(" ff", " aa", 1)):
                self.assertEqual(self.verify(failed, [bad, ref, static]), {})
            self.assertEqual(self.verify(failed, [event, ref, ref]), {})
            self.assertEqual(self.verify(failed | dict(to="X"), [event, ref, static]), {})
            self.assertEqual(self.verify(failed | dict(event_trace=""), [event, ref, static]), {})

    @unittest.skipUnless((CACHE / "upstream/css/css-grid").is_dir(), "requires pinned WPT checkout")
    def test_real_sources_have_two_different_paragraphs_and_bodies(self):
        row = proof._caption_pair(CACHE / "upstream/css/css-grid", "sans")
        self.assertNotEqual(paragraph(row), paragraph(row["reference_case"]))
        self.assertNotEqual(row["children"][-1], row["reference_case"]["children"][-1])


if __name__ == "__main__":
    unittest.main()
