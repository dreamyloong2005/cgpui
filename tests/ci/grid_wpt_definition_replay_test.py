"""Guard the paired assignment, read and geometry traces, including conflicts."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, definition_replay as replay, definitions


class DefinitionReplayTest(unittest.TestCase):
    def test_disjoint_final_states_are_diagnostic_only(self):
        a = dict(kind="assigned", underlying="resolved", property="grid-template-rows",
                 declarations="display:grid", track_inputs=["g", "20px", ""], id=1,
                 to="grid-template-columns:10px\x1egrid-template-columns:20px",
                 expected=["10px", "repeat(1, 10px)"], file="a.html", line=5, status="passed")
        b = dict(kind="resolved", property=a["property"], declarations="display:grid;grid-template-columns:20px",
                 track_inputs=a["track_inputs"], expected=["none"], status="failed")
        groups = {"a.html": [a], "a.tentative.html": [b]}
        replay.conflicts(groups)
        self.assertEqual(b.pop("conflicts_with"), dict(id=1, file="a.html", line=5, expected=a["expected"]))
        self.assertEqual((a["status"], b["status"]), ("passed", "failed"))
        for change in [dict(expected=["10px"]), dict(context={"width": 1}), dict(children=[{"width": 1}])]:
            other = b | change
            replay.conflicts(groups | {"a.tentative.html": [other]})
            self.assertNotIn("conflicts_with", other)
        for write in ["grid-template-columns:invalid", "grid-template-rows:40px"]:
            with self.assertRaises(ValueError):
                replay._snapshot(a | dict(to=write))

    def test_equivalent_track_queries_cannot_use_two_native_answers(self):
        a = dict(kind="assigned", underlying="resolved", property="grid-template-rows",
                 declarations="display:grid", track_inputs=["g", "", ""], id=1, to="",
                 expected=["110px"], actual="110px", file="a.html", line=5, status="passed")
        b = dict(kind="resolved", property=a["property"], declarations="display:grid",
                 track_inputs=a["track_inputs"], expected=["none"], actual="none", status="passed")
        groups = {"a.html": [a], "a.tentative.html": [b]}
        replay.conflicts(groups)
        self.assertEqual(b["status"], "failed")
        self.assertEqual(b["paired_track_read"], {"id": 1, "consistent": False})
        self.assertIn("equivalent", b["error"])
        self.assertEqual(b["conflicts_with"]["expected"], ["110px"])
        # Independent styles may legitimately produce different track strings.
        other = dict(b, context={"width": 50}, status="passed")
        del other["paired_track_read"]
        replay.conflicts(groups | {"a.tentative.html": [other]})
        self.assertNotIn("paired_track_read", other)
        self.assertEqual(other["status"], "passed")

    def test_upstream_short_circuit_never_erases_a_second_mismatch(self):
        first = dict(status="failed", id=1)
        second = dict(status="failed", id=2)
        result = dict(status=0, count=1, read=1, failures=[[0, "first getter"]])
        replay.reconcile([[first, second]], result)
        self.assertEqual(first["definition_check_ids"], [1, 2])
        self.assertEqual(first["definition_message"], "first getter")
        self.assertEqual(second, dict(status="failed", id=2))
        self.assertNotIn("error", first)
        with self.assertRaises(ValueError):
            replay.reconcile([[first, second]], dict(result, read=0))
        replay.reconcile([[first, second]], dict(result, failures=[]))
        self.assertIn("disagree", first["error"])
        self.assertEqual(first["status"], "failed")

    def test_unreviewed_source_and_truncated_pair_fail_closed(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "grid-definition" / next(iter(replay.PIN))
            path.parent.mkdir()
            path.write_text("<script>done()</script>")
            with self.assertRaisesRegex(ValueError, "unreviewed"):
                replay._source(Path(tmp), path.relative_to(tmp).as_posix())
        with self.assertRaisesRegex(ValueError, "incomplete"):
            replay._rows([], False, [])

    def test_pinned_programs_do_not_read_the_browser_grid(self):
        grid = corpus.CACHE / "upstream" / corpus.GRID
        browser = cascade.browser_path()
        if not grid.exists() or not browser:
            self.skipTest("needs WPT cache and Chromium")
        cases = []
        for name in replay.PIN:
            path = grid / "grid-definition" / name
            for row in definitions.cases(path):
                # Bad data deliberately fails every original assertion group.
                value = [0] * (4 * (1 + row["child_count"])) if row["kind"] == "geometry" else "wrong"
                cases.append(dict(row, file="grid-definition/" + name, status="failed",
                                  actual=value, id=len(cases)))
        replay.verify(grid, cases, browser)
        self.assertEqual(sum("conflicts_with" in c for c in cases), 120)
        pairs = [c["paired_track_read"] for c in cases if "paired_track_read" in c]
        self.assertEqual(len(pairs), 152)
        self.assertTrue(all(row["consistent"] for row in pairs))
        self.assertEqual(sum(c.get("definition_replay") == "failed" for c in cases), 228)
        self.assertFalse(any("error" in c for c in cases))
        cases[0]["track_inputs"] = ["not-a-target", "", ""]
        with self.assertRaisesRegex(ValueError, "inconsistent"):
            replay.verify(grid, cases, browser)


if __name__ == "__main__":
    unittest.main()
