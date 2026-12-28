"""Supplemental baseline probes must not change the WPT or its verdict."""
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import grid_1_2, mixed_baseline_proof as proof, protocol


def response(trace, x):
    # Fills and horizontal strokes, right and left borders, two glyphs.
    rows = deepcopy(trace)
    for i, dx in enumerate((0, 0, 11, 0, 0, 1, 1), 18):
        rows[i][0] = x + dx
    return "ok", " ".join(str(v) for rect in rows for v in rect)


class MixedBaselineControls(unittest.TestCase):
    def setUp(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.grid = root / "css/css-grid"
        self.grid.mkdir(parents=True)
        classes = ("slb pbs", "lb", "hr lb", "hl fb", "hl sfb s", "hl slb")
        source = ('<div class="grid t2 vl">' + ''.join(f'<span class="{s}">R<br>S</span>'
                                                      for s in classes) + '</div>').encode()
        ref = source.replace(b'class="lb"', b'style="padding-block-end:12px" class="lb"')
        (self.grid / "panel.html").write_bytes(source)
        (self.grid / "panel-ref.html").write_bytes(ref)
        self.enterContext(patch.dict(proof.PIN, {"panel.html": sha256(source+b"\0"+ref).hexdigest()}))
        panel = proof._panel("panel.html", source, ref) | dict(id=0)
        self.rows = [panel]
        self.answers = [response(panel["actual"], x) for x in (2, 59, 72, 59)*2]
        self.answers.extend(response(panel["actual"], x) for x in (59, 59, 2))
        for i, last in enumerate((53, 63), 1):
            row = deepcopy(panel["reference_case"])
            row["line"] += i
            row["declarations"] = row["declarations"].replace("vertical-lr", "vertical-rl")
            row["children"][2].update(rtl_lines=False, declarations=
                "align-self:baseline;justify-self:self-start;writing-mode:horizontal-tb")
            trace = deepcopy(panel["actual"] + panel["actual"][:7])
            trace[10][0] = last - 6
            for rect in trace[18:25]:
                rect[0] += 44
            self.rows.append(dict(row, status="passed", file="panel.html", reference="panel-ref.html",
                                  id=i, baseline_index=i, reference_case=row, actual=trace, expected_rectangles=trace))
            self.answers.extend(response(trace, x) for x in (last, 46))
        self.native = self.enterContext(patch.object(protocol, "run", return_value=self.answers))

    def audit(self, complete=True):
        files = {"panel.html": dict(selected=True, status="failed", level3=False, tentative=False)}
        before = deepcopy(self.rows)
        summary = dict(method="fixture", full_inventory_accepted=False)
        with patch.object(grid_1_2, "coverage_errors", return_value=[] if complete else ["incomplete"]):
            result = grid_1_2.assess(self.grid, files, self.rows, summary)
        self.assertEqual(before, self.rows)
        self.assertFalse(result["summary"]["accepted"])
        self.assertFalse(result["conflicts"])
        blocker, = result["blockers"]
        self.assertEqual((blocker["id"], blocker["status"]), (0, "failed"))
        return blocker.get("diagnosis", {})

    def test_isolated_changes_on_both_sides_and_adjacent_references(self):
        data = self.audit()["native_controls"]
        expected = dict(rtl_self_end_x=2, rtl_last_baseline_x=59, ltr_self_end_x=72, ltr_last_baseline_x=59)
        self.assertEqual(data["source"], expected)
        self.assertEqual(data["reference"], expected)
        for i, last in enumerate((53, 63), 2):
            self.assertEqual(data[f"vertical_rl_reference_line_{i}"], dict(ltr_last_baseline_x=last, ltr_self_start_x=46))
        queries, = self.native.call_args.args
        self.assertEqual(len(queries), 15)
        for i, q in enumerate(queries[:8]):
            row = deepcopy(self.rows[0] if i < 4 else self.rows[0]["reference_case"])
            child = row["children"][2]
            child["rtl_lines"] = i % 4 < 2
            child["declarations"] = ("align-self:" + ("last baseline" if i % 2 else "self-end")
                                     + ";justify-self:self-end;writing-mode:horizontal-tb"
                                     + (";direction:rtl" if child["rtl_lines"] else "")
                                     + (";align-content:last baseline" if i < 4 else ""))
            self.assertEqual(q, row)

    def test_peer_membership_alone_moves_the_orthogonal_subject(self):
        data = self.audit()["native_controls"]
        self.assertEqual(data["reference_peers"],
                         dict(ab_only_x=59, mn_only_x=59, neither_x=2))
        queries, = self.native.call_args.args
        for q, inactive in zip(queries[8:11], ((1,), (0,), (0, 1)), strict=True):
            row = deepcopy(self.rows[0]["reference_case"])
            for i in inactive:
                row["children"][i]["declarations"] = "align-self:self-end" + (
                    ";justify-self:self-end" if i else "")
            self.assertEqual(q, row)
        self.native.return_value = self.answers[:10] + [self.answers[9]] + self.answers[11:]
        self.assertIn("control_error", self.audit())

    def test_reject_partial_motion_extra_changes_and_probe_failures(self):
        for command, field in [(17, 0), *((j, 0) for j in range(18, 25)), (18, 1), (24, 6), (25, 0)]:
            fields = self.answers[2][1].split()
            fields[7*command+field] = "123"
            self.native.return_value = self.answers[:2] + [("ok", " ".join(fields))] + self.answers[3:]
            self.assertIn("control_error", self.audit())
        for bad in (self.answers[:-1], self.answers[:-1]+[("error", "failed")], [("ok", "nan")]):
            self.native.return_value = bad
            self.assertIn("control_error", self.audit())
        self.native.side_effect = OSError("missing adapter")
        self.assertEqual(self.audit()["control_error"], "missing adapter")

    def test_probes_require_complete_inventory_and_exact_panel(self):
        self.assertNotIn("native_controls", self.audit(False))
        self.rows[1]["reference_case"]["children"][2]["rtl_lines"] = True
        self.assertIn("control_error", self.audit())
        self.rows[0]["actual"][0][0] += 1
        self.assertFalse(self.audit())
        self.native.assert_not_called()
