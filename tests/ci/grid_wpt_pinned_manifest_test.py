"""WPT classifications are independent of native adapter coverage."""
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
import grid_wpt
from grid_wpt_support import corpus, inventory, pinned_manifest, report


class ManifestTest(unittest.TestCase):
    def test_text_is_not_a_harness_and_missing_paths_abort_before_selection(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            (base / "doc.html").write_text("<code>testharness.js</code>")
            (base / "auto.html").write_text("<script src='/resources/testharness.js'></script>")
            (base / "visual.html").write_text("<link rel=help href='https://w3.org/'>")
            files = inventory.inventory(base, ["doc.html", "auto.html", "visual.html"])
            self.assertEqual(dict(pinned_manifest._types(files)),
                             {"doc.html": "support", "auto.html": "testharness", "visual.html": "visual"})
            with self.assertRaisesRegex(ValueError, "source types"):
                pinned_manifest.verify(files)
            self.assertNotIn("manifest_type", files["doc.html"])

    def test_manifest_disagreement_never_changes_runner_expectations(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "MANIFEST.json"
            for version, reason in [(8, "v9"), (9, "manifest differs")]:
                path.write_text(json.dumps(dict(version=version, items={}, url_base="/")))
                with self.assertRaisesRegex(ValueError, reason):
                    pinned_manifest._verify_json(path)

    def test_visual_failures_still_fail_full_inventory(self):
        files = {"a": dict(type="geometry", manifest_type="testharness", selected=True, status="adapted"),
                 "v": dict(type="visual", manifest_type="visual", selected=True, status="failed")}
        checks = [dict(kind="resolved", status="passed"), dict(kind="reftest", status="failed")]
        s = report.summarize(files, checks, "all", "*", False)
        self.assertEqual(s["automatic_file_status"], {"adapted": 1})
        self.assertEqual(s["visual_file_status"], {"failed": 1})
        self.assertFalse(s["full_inventory_accepted"])
        self.assertFalse(s["clean"])

    def test_reference_url_uses_forward_slashes_without_changing_variants(self):
        source = "css/css-grid/nested/test.html"
        row = [source, [["/ref", "=="]], {"fuzzy": [1, 2]}]
        variant = [source + "?v", [["/other", "!="]], {}]
        tree = {"nested": {"test.html": ["blob", row, variant]}}
        items = {"reftest": {"css": {"css-grid": tree}}}
        digest = sha256(json.dumps(items, sort_keys=True, separators=(",", ":")).encode()).hexdigest()
        with tempfile.TemporaryDirectory() as tmp, patch.object(pinned_manifest, "ITEMS", digest):
            path = Path(tmp) / "MANIFEST.json"

            def verify():
                path.write_text(json.dumps(dict(version=9, items=items, url_base="/")))
                pinned_manifest._verify_json(path)

            verify()
            row[0] = None
            verify()
            for target, index, value in ((variant, 0, None), (row, 1, [["/ref", "!="]]), (row, 2, {})):
                old, target[index] = target[index], value
                with self.assertRaisesRegex(ValueError, "manifest differs"):
                    verify()
                target[index] = old

    def test_manifest_url_helper_is_independent_of_both_adapters(self):
        import wpt_manifest_urls
        path = ROOT / "scripts/dev/wpt_manifest_urls.py"
        self.assertEqual(Path(wpt_manifest_urls.__file__).resolve(), path)
        code = path.read_text(encoding="utf-8")
        self.assertLessEqual(len(code.splitlines()), 55)
        for owner in ("grid_wpt_support", "flex_wpt_support"):
            self.assertNotIn(owner, code)
            reader = (path.parent / owner / "pinned_manifest.py").read_text(encoding="utf-8")
            self.assertIn("from wpt_manifest_urls import css_items", reader)

    def test_pinned_coverage(self):
        folder = corpus.CACHE / "upstream"
        if not folder.exists():
            self.skipTest("needs verified WPT checkout")
        grid, paths = corpus.checkout(folder)
        files = inventory.inventory(grid, paths)
        pinned_manifest.verify(files)
        self.assertEqual(Counter(row["manifest_type"] for row in files.values()),
                         {"crashtest": 49, "support": 1295, "print-reftest": 1, "testharness": 779,
                          "reftest": 1864, "visual": 3})
        self.assertEqual(files["test-plan/index.html"]["type"], "support")
        selected = [name for name, row in files.items() if grid_wpt.selected(name, row, "all", "*")]
        self.assertEqual(len(selected), 2696)
        self.assertEqual(sum(files[n]["manifest_type"] == "visual" for n in selected), 3)
        files[selected[0]]["type"] = "support"
        with self.assertRaisesRegex(ValueError, "source types"):
            pinned_manifest.verify(files)


if __name__ == "__main__":
    unittest.main()
