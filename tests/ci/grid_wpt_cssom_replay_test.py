"""Check the CSSOM assertion host separately from native conformance results.

All traces here are synthetic test inputs, not accepted WPT runs. The optional
integration test uses an existing pinned cache only; it never downloads WPT.
"""
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, cssom_replay, evaluate, parsing, wpt_replay


def record(value="row", trace="1\x1erow\x1erow", status="passed"):
    return dict(kind="specified", file="parsing/grid-auto-flow-valid.html",
                declarations="grid-auto-flow:" + value, property="grid-auto-flow",
                cssom_trace=trace, cssom_helper="test_valid_value", status=status)


class CssomReplayTest(unittest.TestCase):
    def test_rows_use_native_reads_not_expected_results(self):
        probe = record("dense row", "1\x1edense\x1ecolumn")
        expected = ["grid-auto-flow", "dense row", "grid-auto-flow", "specified",
                    True, "dense", "column"]
        self.assertEqual(cssom_replay._row(probe), expected)
        probe.update(status="failed", expected=["incorrect"], actual="ignored")
        self.assertEqual(cssom_replay._row(probe), expected)
        probe.update(kind="longhands", declarations="grid-template:10px / 20%",
                     property="grid-template", cssom_helper="test_shorthand_value",
                     cssom_trace="1\x1egrid-template-rows grid-template-columns\x1e")
        self.assertEqual(cssom_replay._row(probe)[:4],
                         ["grid-template", "10px / 20%", "grid-template", "longhands"])
        probe.update(kind="invalid", cssom_helper="test_invalid_value", cssom_trace="0\x1e\x1e")
        self.assertEqual(cssom_replay._row(probe)[4:], [False, "", ""])
        probe.update(kind="computed", cssom_helper="test_computed_value", cssom_trace="missing\x1e\x1e")
        self.assertEqual(cssom_replay._row(probe)[4:], [None, "", ""])

    def test_malformed_traces_never_reach_host(self):
        for trace in ("", "1", "1\x1erow", "yes\x1e\x1e", "0\x1efalse\x1e",
                      "0\x1e\x1erow", "missing\x1erow\x1e", "1\x1erow\x1erow\x1erow"):
            with self.subTest(trace=trace), self.assertRaises(ValueError):
                cssom_replay._row(record(trace=trace))
        for invalid in (dict(declarations=":x"), dict(declarations="grid"),
                        dict(declarations="grid:"), dict(cssom_helper="test_unknown")):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                cssom_replay._row({**record(), **invalid})

    def test_native_trace_request_is_independent_and_required(self):
        case = record()
        del case["cssom_trace"]
        case["expected"] = ["row"]
        trace = "1\x1erow\x1ecolumn"
        with patch.object(evaluate.protocol, "run", return_value=[("ok", "row"), ("ok", trace)]) as run:
            evaluate.evaluate([case])
            native, replay = run.call_args.args[0]
            self.assertEqual((native["kind"], replay["kind"], replay["underlying"]),
                             ("specified", "cssom", "specified"))
            self.assertEqual(case["cssom_trace"], trace)
        del case["cssom_trace"]
        with patch.object(evaluate.protocol, "run", return_value=[("ok", "row"), ("error", "missing")]):
            evaluate.evaluate([case])
        self.assertEqual(case["status"], "failed")
        self.assertNotIn("cssom_trace", case)

    def test_no_partial_group_or_missing_browser_can_pass(self):
        a, b, c = record(), record(), record(status="failed")
        del b["cssom_trace"]
        other = {"kind": "valid", "status": "passed"}
        with patch.object(wpt_replay, "execute") as host:
            cssom_replay.verify(ROOT, [a, b, c, other], Path("unreachable"))
            self.assertEqual([case["status"] for case in (a, b, c, other)],
                             ["unsupported", "unsupported", "failed", "passed"])
            no_browser = record()
            cssom_replay.verify(ROOT, [no_browser], None)
            self.assertEqual(no_browser["status"], "unsupported")
            host.assert_not_called()

    def test_incomplete_or_ambiguous_results_are_rejected(self):
        ok = dict(status=0, count=1, read=1, failures=[])
        for invalid in (dict(status=-1), dict(read=0), dict(count=0), dict(read=True),
                        dict(failures=[[1, "missing"]]), dict(failures=[[0, "a"], [0, "b"]]),
                        dict(failures=[[0, ""]]), dict(failures=[[False, "invalid index"]])):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                cssom_replay.reconcile([record()], {**ok, **invalid})
        with self.assertRaises(ValueError):
            cssom_replay.reconcile([], dict(status=0, count=0, read=0, failures=[]))

    def test_both_directions_of_disagreement_stay_red(self):
        cases = [record(), record(status="failed"), record(status="failed"), record()]
        cssom_replay.reconcile(cases, dict(status=0, count=4, read=4,
                                          failures=[[0, "read"], [2, "write"]]))
        self.assertEqual([c["status"] for c in cases], ["failed"] * 3 + ["passed"])
        self.assertEqual([c["cssom_replay"] for c in cases], ["failed", "passed"] * 2)
        self.assertEqual(cases[0]["cssom_message"], "read")
        self.assertIn("disagree", cases[1]["error"])
        self.assertNotIn("error", cases[2])

    def test_each_helper_digest_and_the_program_inventory_are_required(self):
        with tempfile.TemporaryDirectory() as tmp:
            grid = Path(tmp) / "css-grid"
            support = grid.parent / "support"
            support.mkdir()
            (grid / "parsing").mkdir(parents=True)
            (grid / "parsing" / "changed.html").write_text(
                '<script>test_valid_value("grid-auto-flow", "row");</script>', encoding="utf8")
            with self.assertRaisesRegex(ValueError, "inline WPT CSSOM scripts"):
                cssom_replay._sources(grid)
            # Supply known-good stand-ins for earlier helpers to reach each digest check.
            clean = b"// fixture only"
            hashes = {name: sha256(clean).hexdigest() for name in cssom_replay.HELPERS}
            for name in hashes:
                (support / (name + "-testcommon.js")).write_bytes(clean)
            with patch.object(cssom_replay, "HELPERS", hashes):
                for name in hashes:
                    helper = support / (name + "-testcommon.js")
                    helper.write_bytes(clean + b" changed")
                    with self.subTest(name=name), self.assertRaisesRegex(ValueError, "helper: " + name):
                        cssom_replay._program(grid, [])
                    helper.write_bytes(clean)
        with self.assertRaises(ValueError):
            cssom_replay._literal_program('test_valid_value("grid","none"); eval("extra")')
        self.assertFalse(cssom_replay._literal_program("document.body.innerHTML = '';"))


class CachedCssomReplayTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.grid = corpus.CACHE / "upstream" / corpus.GRID
        cls.browser = cascade.browser_path()
        if not cls.grid.is_dir() or not cls.browser or not cls.browser.is_file():
            raise unittest.SkipTest("requires existing pinned Grid WPT cache and Chromium")

    def test_pinned_helpers_detect_mutations_independently(self):
        # Fixed stand-ins for the native CSSOM facade. Deliberately alter
        # first reads, round trips and acceptance without changing fixture JS.
        rows = []
        for variant, values in (
                ("valid", ["row", "column", "dense", "dense", "dense", "column dense", "column dense"]),
                ("invalid", [None] * 3),
                ("computed", ["row", "column", "dense", "column dense", "dense", "column dense", "dense"])):
            name = f"parsing/grid-auto-flow-{variant}.html"
            group = [c for c in parsing.cases(self.grid / name) if "cssom_helper" in c]
            for case, value in zip(group, values, strict=True):
                trace = "0\x1e\x1e" if value is None else "\x1e".join(("1", value, value))
                case.update(file=name, status="passed", cssom_trace=trace, expected=["ignored"])
            rows.extend(group)
        rows[0]["cssom_trace"] = "1\x1ecolumn\x1ecolumn"
        rows[1]["cssom_trace"] = "1\x1ecolumn\x1erow"
        rows[7]["cssom_trace"] = "1\x1eauto\x1eauto"
        rows[10]["cssom_trace"] = "0\x1e\x1e"  # property exists but CSS.supports rejects value
        rows[11]["cssom_trace"] = "missing\x1e\x1e"  # property itself is missing
        rows[12]["cssom_trace"] = "1\x1edense\x1erow"
        cssom_replay.verify(self.grid, rows, self.browser)
        for key in ("cssom_replay", "status"):
            self.assertEqual([i for i, row in enumerate(rows) if row[key] == "failed"], [0, 1, 7, 10, 11, 12])
        self.assertIn("round-trip", rows[1]["cssom_message"])
        self.assertIn("supported value", rows[10]["cssom_message"])
        self.assertIn("computed style", rows[11]["cssom_message"])
        self.assertIn("round-trip", rows[12]["cssom_message"])

    def test_shorthand_replay_detects_bad_read_and_unrelated_longhands(self):
        name = "parsing/grid-template-shorthand.html"
        rows = parsing.cases(self.grid / name)
        fields = "grid-template-areas grid-template-columns grid-template-rows"
        values = [
            ("none", "none", "none"),
            ("none", "20%", "10px"),
            ("none", "fit-content(calc(0.5em + 10px))", "fit-content(calc(-0.5em + 10px))"),
            ('"a a a" "b b b"', "auto 1fr auto", "[header-top] auto [header-bottom main-top] 1fr [main-bottom]"),
            ('"a a a" "b b b"', "auto 1fr auto", "auto 1fr"),
            ('"a a a" "b b b"', "auto 1fr auto", "auto 1fr"),
            ('"a a a" "b b b" "c c c"', "auto 1fr auto", "auto 1fr auto"),
        ]
        for row, text in zip(rows, (s for group in values for s in (*group, fields)), strict=True):
            second = "" if row["kind"] == "longhands" else text
            row.update(file=name, status="passed", cssom_trace="\x1e".join(("1", text, second)))
        rows[1]["cssom_trace"] = "1\x1eincorrect\x1eincorrect"
        rows[7]["cssom_trace"] = "1\x1e" + fields + " column-gap\x1e"
        cssom_replay.verify(self.grid, rows, self.browser)
        self.assertEqual([i for i, r in enumerate(rows) if r["cssom_replay"] == "failed"], [1, 7])

    def test_missing_record_is_not_a_shorter_passing_run(self):
        incomplete = [record("row"), record("column", "1\x1ecolumn\x1ecolumn")]
        with self.assertRaises(ValueError):
            cssom_replay.verify(self.grid, incomplete, self.browser)


if __name__ == "__main__":
    unittest.main()
