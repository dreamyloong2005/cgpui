"""Flexbox inventory gating must not depend on native adapter availability."""
from collections import Counter
from hashlib import sha1, sha256
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, manifest_generator, pinned_manifest


class CorpusTest(unittest.TestCase):
    def test_invalid_supplied_checkout_never_fetches(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(corpus, "fetch") as fetch:
            with self.assertRaisesRegex(ValueError, "not a WPT checkout"):
                corpus.checkout(Path(tmp))
            fetch.assert_not_called()
            self.assertEqual(list(Path(tmp).iterdir()), [])

    def test_helper_content_and_complete_set_are_pinned(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            (root / "a").write_bytes(b"a")
            blob = sha1(b"blob 1\0a").hexdigest().encode()
            digest = sha256(b"a\0" + sha256(b"a").digest()).hexdigest()
            self.assertEqual(corpus.checked_bytes(root, {"a": blob}, digest), {"a": b"a"})
            with self.assertRaisesRegex(ValueError, "incomplete"):
                corpus.checked_bytes(root, {}, digest)
            (root / "a").write_bytes(b"b")
            with self.assertRaisesRegex(ValueError, "content mismatch"):
                corpus.checked_bytes(root, {"a": blob}, digest)

    def test_bad_manifest_is_not_a_filtered_pass(self):
        for version, msg in ((8, "v9"), (9, "manifest differs")):
            with self.assertRaisesRegex(ValueError, msg):
                pinned_manifest.canonical(dict(version=version, url_base="/", items={}))
        with self.assertRaisesRegex(ValueError, "file types"):
            pinned_manifest.verify({"test.html": dict(type="support")})

    def test_variants_keep_their_own_references(self):
        row = inventory._record("t.html", "reftest", [
            [None, [["/a", "=="]], {}], ["css/css-flexbox/t.html?b", [["/b", "!="]], {}]])
        self.assertEqual(row["urls"], ["/css/css-flexbox/t.html", "/css/css-flexbox/t.html?b"])
        self.assertEqual(row["variants"][1]["references"], [["/b", "!="]])

    def test_manifest_generation_is_isolated_from_the_runner(self):
        source = Path(manifest_generator.__file__).read_text(encoding="utf-8")
        self.assertIn('"-I", "-S", "-B"', source)
        self.assertIn("corpus.checked_bytes", source)
        for leaf in (corpus, inventory, manifest_generator, pinned_manifest):
            code = Path(leaf.__file__).read_text(encoding="utf-8")
            self.assertNotIn("grid_wpt_support", code)
            self.assertLessEqual(len(code.splitlines()), 145)


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class PinnedCorpusTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder, cls.names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(cls.folder, cls.names)

    def test_manifest_totals_do_not_count_support_as_urls(self):
        self.assertEqual(len(self.names), 2093)
        self.assertEqual(Counter(r["type"] for r in self.rows.values()),
                         dict(support=604, reftest=1027, testharness=393, crashtest=29,
                              manual=21, visual=16, **{"print-reftest": 3}))
        urls = [url for row in self.rows.values() for url in row["urls"]]
        self.assertEqual(len(urls), 1489)
        self.assertEqual(len(set(urls)), len(urls))
        self.assertEqual(self.rows["flex-grow-001-ref.xht"]["urls"], [])
        self.assertEqual(self.rows["flex-grow-001.xht"]["type"], "reftest")
        self.assertEqual(self.rows["flexbox-align-self-baseline-horiz-001a.xhtml"]["type"], "reftest")
        self.assertIn("fuzzy", self.rows["align-content-001.htm"]["variants"][0]["metadata"])
        self.assertEqual(self.rows["inline-flexbox-vertical-rl-image-flexitem-crash-print.html"]
                         ["references"], [["/common/blank.html", "!="]])
        for row in self.rows.values():
            for ref, _ in row["references"]:
                self.assertTrue((self.folder.parents[1] / ref.lstrip("/")).is_file(), ref)

    def test_generator_reproduces_canonical_items_and_rejects_reference_changes(self):
        root = self.folder.parents[1]
        doc = manifest_generator.generate(root)
        cached = json.loads((corpus.CACHE / "MANIFEST.json").read_bytes())
        self.assertEqual(pinned_manifest.canonical(doc), pinned_manifest.canonical(cached))
        doc["items"]["reftest"]["css"]["css-flexbox"]["align-content-001.htm"][1][1][0][1] = "!="
        with self.assertRaisesRegex(ValueError, "manifest differs"):
            pinned_manifest.canonical(doc)

    def test_implicit_reference_url_is_only_the_default_source_path(self):
        doc = json.loads((corpus.CACHE / "MANIFEST.json").read_bytes())
        row = doc["items"]["print-reftest"]["css"]["css-flexbox"][
            "inline-flexbox-vertical-rl-image-flexitem-crash-print.html"][1]
        row[0] = "css/css-flexbox/inline-flexbox-vertical-rl-image-flexitem-crash-print.html"
        expected = pinned_manifest.canonical(doc)
        row[0] = None
        self.assertEqual(pinned_manifest.canonical(doc), expected)
        self.assertIsNone(row[0])
        for invalid in ("", False, "css/css-flexbox/other.html", "?variant"):
            row[0] = invalid
            with self.assertRaisesRegex(ValueError, "manifest differs"):
                pinned_manifest.canonical(doc)


if __name__ == "__main__":
    unittest.main()
