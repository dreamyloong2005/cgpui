"""A trace with skipped paint or an unverified last-baseline host is not a conflict proof."""
from copy import deepcopy
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import cascade, corpus, export_order_proof as proof, grid_panels, inventory, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID
PINNED = all((GRID / p).is_file() for p in (proof.NAME, proof.REF))


def replay(queries):
    # Independent controls for the same 20px Ahem line in either row.
    out = []
    for q in queries:
        single = len(q["children"]) == 2
        last = q["context"].get("last_line")
        baseline = (23 if single else 60) if last else 39
        h = 69 if single else 94
        trace = (f"80 {h} {baseline} : 0 0 80 {h} 211 211 211 0 0 80 7 128 128 128 "
                 "0 7 40 32 0 0 255 40 7 20 20 0 0 0")
        if not single:
            trace += " 0 44 20 20 0 0 0"
        out.append(("ok", trace))
    return out


class ExportOrderProof(unittest.TestCase):
    def setUp(self):
        self.cases = [proof._panel(i, 20+i) for i in range(4)]

    def test_two_baseline_sources_and_an_independent_abspos_control(self):
        self.assertEqual([c["frame"] for c in self.cases],
                         [[80, 75, 21], [80, 100, 45], [80, 75, 45], [80, 75, 45]])
        self.assertEqual([c["expected_frame"][2] for c in self.cases], [21]*4)
        self.assertEqual(self.cases[1]["actual"][-1], [0, 50, 20, 20, 0, 0, 0])
        for row in self.cases:
            self.assertEqual(sorted(row["actual"]), sorted(row["expected_rectangles"]))
        with patch.object(proof.protocol, "run", side_effect=replay):
            self.assertTrue(proof._controls())

    @unittest.skipUnless(PINNED, "requires cached WPT")
    def test_last_baseline_control_and_three_first_baselines(self):
        before = deepcopy(self.cases)
        with patch.object(proof.protocol, "run", side_effect=replay) as run:
            result = proof.verify(GRID, self.cases)
            calls = run.call_args.args[0]
            self.assertEqual(len(calls), 4)
            self.assertEqual([q["context"].get("last_line", False) for q in calls], [False, True]*2)
            self.assertTrue(all(q["context"]["border_top"] == 7 and q["children"][0]["height"] == 32
                                for q in calls))
        self.assertEqual(self.cases, before)
        self.assertEqual(list(result), [21, 22, 23])
        for evidence in result.values():
            self.assertEqual(evidence["rule"], "grid-order-before-synthesis")
            self.assertEqual(evidence["last_baseline_control_id"], 20)
            self.assertEqual((evidence["synthesized_first"], evidence["first_natural"]), (45, 21))

    @unittest.skipUnless(PINNED, "requires cached WPT")
    def test_incomplete_or_changed_panels_reject_the_entire_group(self):
        with patch.object(proof.protocol, "run", side_effect=replay) as run:
            for i in range(4):
                self.assertEqual(proof.verify(GRID, self.cases[:i] + self.cases[i+1:]), {})
                self.assertEqual(proof.verify(GRID, self.cases + [self.cases[i]]), {})
                for key in self.cases[i]:
                    altered = deepcopy(self.cases)
                    del altered[i][key]
                    self.assertEqual(proof.verify(GRID, altered), {}, (i, key))
                for change in (dict(line=1), dict(panel_index=True), dict(id=1), dict(native_error=True),
                               dict(status="unsupported"), dict(error="unrelated"), dict(differing_pixels=1)):
                    altered = deepcopy(self.cases)
                    altered[i].update(change)
                    self.assertEqual(proof.verify(GRID, altered), {}, (i, change))
                for key in ("frame", "expected_frame", "actual", "expected_rectangles"):
                    for j in range(len(self.cases[i][key])):
                        altered = deepcopy(self.cases)
                        if key in ("actual", "expected_rectangles"):
                            altered[i][key][j][2] += 1
                        else:
                            altered[i][key][j] += 1
                        self.assertEqual(proof.verify(GRID, altered), {}, (i, key, j))
            for bad_host in ({}, {"last_line": False}, {"last_line": 1}):
                altered = deepcopy(self.cases)
                altered[0]["context"].pop("last_line")
                altered[0]["context"].update(bad_host)
                self.assertEqual(proof.verify(GRID, altered), {})
            for key, value in (("height", 39), ("declarations", "align-self:baseline")):
                altered = deepcopy(self.cases)
                altered[1]["children"][0][key] = value
                self.assertEqual(proof.verify(GRID, altered), {})
            run.assert_not_called()

    @unittest.skipUnless(PINNED, "requires cached WPT")
    def test_both_files_and_all_controls_must_match(self):
        with tempfile.TemporaryDirectory() as folder, patch.object(proof.protocol, "run") as run:
            root = Path(folder)
            (root/"alignment").mkdir()
            for change in (proof.NAME, proof.REF):
                for name in (proof.NAME, proof.REF):
                    (root/name).write_bytes((GRID/name).read_bytes() + (b"\n" if change == name else b""))
                self.assertEqual(proof.verify(root, self.cases), {})
            run.assert_not_called()
        for i in range(4):
            def bad_output(queries):
                answers = replay(queries)
                answers[i] = ("ok", answers[i][1].replace("0 7 40 32", "0 7 40 33"))
                return answers
            with patch.object(proof.protocol, "run", side_effect=bad_output):
                self.assertEqual(proof.verify(GRID, self.cases), {})
        for result in ([], [("error", "")]*4, [("ok", "invalid")]*4):
            with patch.object(proof.protocol, "run", return_value=result):
                self.assertEqual(proof.verify(GRID, self.cases), {})
        with patch.object(proof.protocol, "run", side_effect=lambda qs: replay(qs)[::-1]):
            self.assertEqual(proof.verify(GRID, self.cases), {})

    @unittest.skipUnless(PINNED and cascade.browser_path(), "requires cached WPT and Chromium")
    def test_native_trace_shape_through_the_pinned_cascade_and_panel_comparison(self):
        files = inventory.inventory(GRID, [proof.NAME, proof.REF])
        rows = reftest.collect(GRID, files, [proof.NAME], cascade.browser_path())[proof.NAME]
        for parsed, recorded in zip(rows, self.cases, strict=True):
            trace = " ".join(map(str, recorded["frame"])) + " : "
            trace += " ".join(str(n) for r in recorded["actual"] for n in r)
            result = grid_panels.compare(parsed, trace, [])
            self.assertEqual(parsed | dict(file=proof.NAME, id=recorded["id"]) | result, recorded)


if __name__ == "__main__":
    unittest.main()
