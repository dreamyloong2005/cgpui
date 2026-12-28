"""Native style path trace, same-element mutation sequences, and host checks."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from hashlib import sha256
from unittest.mock import patch
from grid_wpt_support import cascade, corpus, inheritance, parsing, relayout, wpt_replay

GRID = corpus.CACHE / "upstream" / corpus.GRID


class StylePathTest(unittest.TestCase):
    def test_upgrade_only_adds_missing_verified_cache_helper(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / ".git").mkdir()
            (root / "resources").mkdir()
            path = root / "resources/testharness.js"
            data = b"// test harness"
            with patch.object(corpus, "git", return_value=data):
                with self.assertRaisesRegex(ValueError, "untrusted"):
                    corpus._upgrade(root)
                self.assertFalse(path.exists())
                with patch.dict(wpt_replay.SCRIPTS, {path.name: sha256(data).hexdigest()}):
                    with self.assertRaisesRegex(ValueError, "untrusted"):
                        corpus._upgrade(root)
                self.assertEqual(path.read_bytes(), data)
                image = root / corpus.SHARED_PNG
                self.assertFalse(image.exists())
                with patch.object(corpus, "SHARED_PNG_SHA256", sha256(data).hexdigest()):
                    corpus._upgrade(root)
                    self.assertEqual(image.read_bytes(), data)
                path.write_bytes(b"existing file")
                image.write_bytes(b"existing image")
                corpus._upgrade(root)
                self.assertEqual(path.read_bytes(), b"existing file")
                self.assertEqual(image.read_bytes(), b"existing image")
            with patch.object(corpus, "verify", return_value=[]), patch.object(corpus, "_upgrade") as upgrade:
                corpus.checkout(root)
                upgrade.assert_not_called()

    @unittest.skipUnless((GRID / "parsing").is_dir(), "no cached WPT")
    def test_draft_grammar_is_distinct_from_display_context(self):
        files = sorted((GRID / "parsing").glob("*intrinsic*.tentative.html"))
        self.assertEqual(len(files), 10)
        probes = [c for path in files for c in parsing.cases(path)]
        self.assertEqual(len(probes), 172)
        self.assertEqual(sum(c["kind"] == "resolved" for c in probes), 64)
        for case in probes:
            context = case["context"]
            if case["kind"] == "resolved":
                self.assertEqual(context["grid_profile"], 1)
                self.assertEqual(context["lane_rows"], case["property"] == "grid-template-rows")
            else:
                self.assertEqual(context["grid_profile"], 2)

    def test_unreviewed_sources_rejected(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "inheritance.html"
            path.write_text("<script>assert_not_inherited('a','b','c')</script>")
            with self.assertRaisesRegex(ValueError, "untrusted"):
                inheritance.cases(path)
            with self.assertRaisesRegex(ValueError, "unreviewed"):
                relayout.cases(path, relayout.MINIMUM)

    def test_no_partial_trace_success(self):
        cases = [dict(kind="inheritance", status="failed"),
                 dict(kind="inheritance", status="passed", actual="auto")]
        inheritance.verify(ROOT, cases, Path("unreachable"))
        self.assertEqual([c["status"] for c in cases], ["failed", "unsupported"])

    @unittest.skipUnless((GRID / "inheritance.html").exists(), "no cached WPT")
    def test_native_inputs(self):
        cases = inheritance.cases(GRID / "inheritance.html")
        self.assertEqual(len(cases), 60)
        self.assertEqual(cases[4]["underlying"], "grid-auto-columns:10px")
        self.assertEqual(cases[5]["declarations"], "grid-auto-columns:inherit")
        self.assertEqual(cases[4]["expected"], ["auto"])
        self.assertEqual(cases[5]["expected"], ["10px"])
        for name, count in [(relayout.MINIMUM, 7), (relayout.REGROW, 3), (relayout.WRAP, 2)]:
            [case] = relayout.cases(GRID / name, name)
            self.assertEqual(len(case["to"].split("\x1e")), count)
            self.assertEqual(case["phases"], count)
            if name == relayout.REGROW:
                self.assertEqual(case["children"][0]["min_height"], 0)
                self.assertEqual(case["expected"], ["150 50 150"])
            if name == relayout.WRAP:
                self.assertEqual(case["children"][0]["min_content"], 30)

    @unittest.skipUnless((GRID / "inheritance.html").exists() and cascade.browser_path(),
                         "needs cached WPT and Chromium")
    def test_real_helper_detects_bad_unset_and_inherit(self):
        # Synthetic getter values only for testing the host's wiring.
        cases = inheritance.cases(GRID / "inheritance.html")
        for c in cases:
            c.update(status="passed", actual=c["expected"][0], expected=["not a host input"])
        cases[4]["actual"] = "10px"
        cases[11]["actual"] = "row"
        inheritance.verify(GRID, cases, cascade.browser_path())
        failures = [c for c in cases if c["status"] == "failed"]
        self.assertEqual([c["property"] for c in failures], ["grid-auto-columns", "grid-auto-flow"])
        self.assertEqual(sum(c.get("cssom_replay") == "passed" for c in cases), 18)
        with self.assertRaises(ValueError):
            inheritance.verify(GRID, cases[:-1], cascade.browser_path())
