"""Keep overflowing Lanes geometry separate from attested Grid 1/2 conflicts."""
from copy import deepcopy
from contextlib import ExitStack
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import baseline_safety_proof as ordinary, corpus, grid_1_2, lanes_baseline_safety as lanes

GRID = corpus.CACHE / "upstream" / corpus.GRID
LIMITS = ("0px", "75px", "88px", "100px", "150px", "auto")
WIDTHS = (75, 75, 88, 100, 100, 100)


def source(rl, draft):
    lines = [""] * ((56 if rl else 55) if draft else 57)
    name = "grid-lanes" if draft else "grid"
    height = "" if draft else ' data-expected-height="100"'
    for cap, width in zip(LIMITS, WIDTHS, strict=True):
        x = width - 100 if rl else 0
        lines.extend([
            f'<div class="{name}" style="grid-template-columns: minmax(auto, {cap});">',
            f'  <div class="item1" data-offset-x="{x}" data-offset-y="0"></div>',
            f'  <div class="item2" data-offset-x="{x+50}" data-offset-y="50"></div>',
            f'  <div class="area" data-expected-width="{width}"{height}></div>',
            '</div>', ''])
    return "\n".join(lines).encode()


def controls(draft):
    # Fixed track widths and both physical x offsets. Only the ordinary
    # Grid area spans two rows; the Lanes stacking container has zero height.
    values = [(width, 0, 50) for width in WIDTHS]*2
    for rl in (False, True):
        for rtl in (False, True):
            values.extend([(88, -12, 38) if rtl else (88, 0, 50),
                           (120, 20, 70) if rl else (120, 0, 50),
                           (88, 8, 38) if rl else (88, 0, 30)])
    edges = [0]*32
    edges[15] = edges[21] = 25
    answers = []
    for i, (width, x, second) in enumerate(values):
        boxes = [0, 0, width if i >= 12 else 0, 0, x, 0, 50, 50, second, 50, 50, 50,
                 0, 0, width, 0 if draft else 100]
        answers.append(("ok", " ".join(map(str, [*boxes, ":", *edges]))))
    return answers


class LanesBaselineSafetyTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        self.grid = root / "css/css-grid"
        self.pins = self.enterContext(ExitStack())
        for pin, draft in ((ordinary.PIN, False), (lanes.PIN, True)):
            hashes = {}
            for key in pin:
                path = self.grid / lanes.PAIR[key] if draft else root / key
                data = source(path.name.endswith("rl.html"), draft) if path.suffix == ".html" else key.encode()
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
                hashes[key] = sha256(data).hexdigest()
            self.pins.enter_context(patch.dict(pin, hashes))
        peers, drafts = [], []
        for flow in ("lr", "rl"):
            lines = source(flow == "rl", True).decode().splitlines()
            original = source(flow == "rl", False).decode().splitlines()
            for i, cap in enumerate(ordinary.MAXIMA):
                peer = ordinary._panel(original, flow, i)
                case = lanes._panel(lines, flow, i, peer, lanes._lane(flow, cap))
                peers.append(dict(peer, id=12+len(peers)))
                drafts.append(dict(case, id=len(drafts)))
        self.rows = drafts + peers
        self.native = self.enterContext(patch.object(ordinary.protocol, "run", return_value=controls(False)))
        self.proofs = ordinary.verify(self.grid, self.rows)
        self.assertEqual(set(self.proofs), {18, 19, 20})
        self.native.reset_mock()
        self.native.return_value = controls(True)

    def audit(self, draft=True):
        files = {row["file"]: dict(selected=True, status="failed" if row["file"].endswith("rl.html") else "adapted",
                                   level3=draft and row["file"].startswith("grid-lanes/"), tentative=False)
                 for row in self.rows}
        summary = dict(method="fixture", full_inventory_accepted=False)
        with patch.object(grid_1_2, "coverage_errors", return_value=[]):
            return grid_1_2.assess(self.grid, files, self.rows, summary)

    def test_draft_geometry_requires_both_hosts_and_never_rewrites_results(self):
        before = deepcopy(self.rows)
        self.native.side_effect = [controls(False), controls(True)]
        result = self.audit()
        self.assertEqual(before, self.rows)
        self.assertFalse(result["full_inventory_accepted"])
        self.assertEqual([x["id"] for x in result["conflicts"]], [18, 19, 20])
        self.assertEqual([x["id"] for x in result["draft_differences"]], [6, 7, 8])
        self.assertTrue(result["summary"]["accepted"])
        self.assertEqual(result["summary"]["rules"], {"baseline-group-safe-overflow": 3})
        for i, entry in enumerate(result["draft_differences"]):
            evidence = entry["evidence"]
            self.assertEqual(entry["scope"], "level3")
            self.assertEqual(evidence["rule"], "lane-baseline-group-safe-overflow")
            self.assertEqual(evidence["ordinary_grid_control"], 18+i)
            self.assertEqual(evidence["mirrored_control"], i)
            self.assertEqual(evidence["matching_width_control"], 9)
            self.assertEqual(evidence["safe_x"], [0, 50])
            self.assertEqual(evidence["unsafe_x"], [WIDTHS[i]-100, WIDTHS[i]-50])
        probes = self.native.call_args.args[0]
        self.assertEqual(len(probes), 24)
        for i, probe in enumerate(probes):
            self.assertIn("display:grid-lanes;", probe["declarations"])
            self.assertTrue(probe["context"]["lane_baselines"])
            self.assertFalse(probe["context"]["lane_rows"])
            self.assertEqual([b["line_height"] for b in probe["children"][:2]], [50, 50])
            if i >= 12:
                self.assertIn("direction:rtl" if i % 6 >= 3 else "direction:ltr", probe["declarations"])
                self.assertEqual(probe["children"][0]["baseline_x"], 5 if i % 3 == 2 else 25)

    def test_scope_and_transport_fail_closed(self):
        for draft, answers in ((False, controls(True)), (True, OSError("adapter error")), (True, [])):
            self.native.side_effect = [controls(False), answers]
            result = self.audit(draft)
            self.assertEqual(result["draft_differences"], [])
            self.assertEqual([x["id"] for x in result["blockers"]], [6, 7, 8])
            self.assertFalse(result["summary"]["accepted"])
            if isinstance(answers, OSError):
                self.assertIn("adapter error", str(result["summary"]["coverage_errors"]))

    def test_other_draft_geometry_still_blocks(self):
        self.rows.append(dict(self.rows[6], id=24, file="grid-lanes/other-geometry.html"))
        self.native.side_effect = [controls(False), controls(True)]
        result = self.audit()
        self.assertFalse(result["summary"]["accepted"])
        self.assertEqual([x["id"] for x in result["blockers"]], [24])
        self.assertEqual([x["id"] for x in result["draft_differences"]], [6, 7, 8])

    @unittest.skipUnless((GRID / lanes.PAIR["rl"]).exists(), "pinned WPT unavailable")
    def test_pinned_sources_and_shared_helpers(self):
        self.pins.close()
        self.native.side_effect = [controls(False), controls(True)]
        proofs = ordinary.verify(GRID, self.rows)
        self.assertEqual(set(lanes.verify(GRID, self.rows, proofs)), {6, 7, 8})

    def test_all_sources_and_authored_assertions_are_required(self):
        for path in self.grid.rglob("*.html"):
            data = path.read_bytes()
            path.write_bytes(data+b" ")
            self.assertEqual(lanes.verify(self.grid, self.rows, self.proofs), {})
            path.write_bytes(data)
        path = self.grid / lanes.PAIR["rl"]
        changed = path.read_bytes().replace(b'x="-25"', b'x="-24"', 1)
        path.write_bytes(changed)
        lanes.PIN["rl"] = sha256(changed).hexdigest()
        self.assertEqual(lanes.verify(self.grid, self.rows, self.proofs), {})
        self.native.assert_not_called()

    def test_replay_and_linked_proofs_cannot_be_missing_or_modified(self):
        rows = self.rows
        for changed in (rows[1:], rows[:-1], rows[::-1], rows+rows[:1], rows+[{"id": 1}]):
            self.assertEqual(lanes.verify(self.grid, changed, self.proofs), {})
        for i, row in enumerate(rows):
            for key in ("actual", "wpt_messages", "checks", "differences", "used_edges", "status", "check_layout",
                        "children", "context", "declarations", "error", "native_error", "line", "id"):
                changed = rows[:i]+[row | {key: False}]+rows[i+1:]
                self.assertEqual(lanes.verify(self.grid, changed, self.proofs), {})
        for i, proof in self.proofs.items():
            for key in proof:
                altered = self.proofs | {i: proof | {key: None}}
                self.assertEqual(lanes.verify(self.grid, rows, altered), {})
        self.assertEqual(lanes.verify(self.grid, rows, {}), {})
        self.native.assert_not_called()

    def test_all_lane_controls_must_match(self):
        for i, (_, value) in enumerate(controls(True)):
            for bad in (("ok", "1"+value), ("error", value), ("ok", value[:-1]+"1")):
                answers = controls(True)
                answers[i] = bad
                self.native.return_value = answers
                self.assertEqual(lanes.verify(self.grid, self.rows, self.proofs), {})


if __name__ == "__main__":
    unittest.main()
