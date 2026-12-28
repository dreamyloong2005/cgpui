"""Safe positioning of an overflowing baseline group needs more than a negative x."""
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import corpus, baseline_safety_proof as proof

GRID = corpus.CACHE / "upstream" / corpus.GRID
PREFIX = "layout-algorithm/grid-minimum-contribution-baseline-shim-vertical-"
TRACKS = ("0px", "75px", "88px", "100px", "150px", "auto")
WIDTHS = (75, 75, 88, 100, 100, 100)
EDGES = [0]*32
EDGES[15] = EDGES[21] = 25


def rectangles(width, x, second, root=0):
    return [0, 0, root, 0, x, 0, 50, 50, second, 50, 50, 50, 0, 0, width, 100]


def source(rl):
    lines = [""]*57
    for limit, width in zip(TRACKS, WIDTHS, strict=True):
        start = width - 100 if rl else 0
        lines.extend([
            f'<div class="grid" style="grid-template-columns: minmax(auto, {limit});">',
            f'  <div class="item1" data-offset-x="{start}" data-offset-y="0"></div>',
            f'  <div class="item2" data-offset-x="{start+50}" data-offset-y="50"></div>',
            f'  <div class="area" data-expected-width="{width}" data-expected-height="100"></div>',
            '</div>', ''])
    return "\n".join(lines).encode()


def answers():
    # From left to right: panel width, physical x offsets and container width.
    boxes = [rectangles(w, 0, 50) for w in WIDTHS]*2
    for rl in (False, True):
        for rtl in (False, True):
            boxes.append(rectangles(88, -12 if rtl else 0, 38 if rtl else 50, 88))
            boxes.append(rectangles(120, 20 if rl else 0, 70 if rl else 50, 120))
            # Alter the first baseline by 20px; the group now fits 88px.
            boxes.append(rectangles(88, 8 if rl else 0, 38 if rl else 30, 88))
    return [("ok", " ".join(map(str, [*b, ":", *EDGES]))) for b in boxes]


class BaselineSafetyTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.grid = self.root / "css/css-grid"
        hashes = {}
        for name in proof.PIN:
            file = self.root / name
            file.parent.mkdir(parents=True, exist_ok=True)
            data = source(name.endswith("rl.html")) if name.endswith(".html") else name.encode()
            file.write_bytes(data)
            hashes[name] = sha256(data).hexdigest()
        self.fake = patch.dict(proof.PIN, hashes)
        self.fake.start()
        self.addCleanup(self.fake.stop)
        self.rows = []
        for mode in ("lr", "rl"):
            lines = source(mode == "rl").decode().splitlines()
            for i in range(6):
                panel = proof._panel(lines, mode, i)
                self.rows.append(dict(panel, id=13+len(self.rows)))
        native = patch.object(proof.protocol, "run", return_value=answers())
        self.runner = native.start()
        self.addCleanup(native.stop)

    def test_compare_full_pairs_and_prove_only_three_unsafe_origins(self):
        before = deepcopy(self.rows)
        result = proof.verify(self.grid, self.rows)
        self.assertEqual(self.rows, before)
        self.assertEqual(set(result), {19, 20, 21})
        self.runner.assert_called_once()
        probes = self.runner.call_args.args[0]
        self.assertEqual(len(probes), 24)
        for i, row in enumerate(self.rows):
            self.assertEqual(row["actual"], rectangles(WIDTHS[i % 6], 0, 50))
            self.assertEqual(row["used_edges"], EDGES)
            self.assertEqual(probes[i], {k: row[k] for k in (
                "kind", "property", "declarations", "children", "context")})
            if 6 <= i < 9:
                item = result[row["id"]]
                self.assertEqual(item["rule"], "baseline-group-safe-overflow")
                self.assertEqual(item["track_width"], WIDTHS[i-6])
                self.assertEqual(item["group_width"], 100)
                self.assertEqual(item["shims"], [50, 0])
                self.assertEqual(item["unsafe_x"], [WIDTHS[i-6]-100, WIDTHS[i-6]-50])
                self.assertEqual(item["safe_x"], [0, 50])
                self.assertEqual(item["matching_width_control"], 22)
                controls = item["native_controls"]
                self.assertEqual(len(controls), 12)
                self.assertEqual(controls[3], dict(writing_mode="vertical-lr", direction="rtl",
                                                   track=88, group=100, x=[-12, 38]))
                self.assertEqual(controls[8], dict(writing_mode="vertical-rl", direction="ltr",
                                                   track=88, group=80, x=[8, 38]))
                self.assertEqual([d["ordinal"] for d in row["differences"]], [0, 2])
            else:
                self.assertEqual(row["check_layout"], ["passed"]*6)
        for j, query in enumerate(probes[12:]):
            width = (88, 120, 88)[j % 3]
            rtl = j % 6 >= 3
            self.assertEqual(query["context"], dict(width=width, height=0, em=0))
            self.assertIn(f"grid-template-columns:{width}px;", query["declarations"])
            self.assertIn("direction:rtl" if rtl else "direction:ltr", query["declarations"])
            children = deepcopy(self.rows[6 if j >= 6 else 0]["children"])
            if j % 3 == 2:
                children[0]["baseline_x"] = 5
            self.assertEqual(query["children"], children)

    @unittest.skipUnless((GRID / (PREFIX+"rl.html")).exists(), "pinned WPT unavailable")
    def test_pinned_fixtures_and_check_layout_helpers(self):
        self.fake.stop()
        self.assertEqual(set(proof.verify(GRID, self.rows)), {19, 20, 21})

    def test_digest_and_authored_assertions_must_agree(self):
        self.assertEqual(proof.verify(None, self.rows), {})
        self.assertEqual(proof.verify(self.root, self.rows), {})
        for name in proof.PIN:
            file = self.root / name
            data = file.read_bytes()
            file.write_bytes(data+b" ")
            self.assertEqual(proof.verify(self.grid, self.rows), {})
            file.unlink()
            self.assertEqual(proof.verify(self.grid, self.rows), {})
            file.write_bytes(data)
        key = "css/css-grid/"+PREFIX+"rl.html"
        data = source(True).replace(b'x="-25"', b'x="-24"', 1)
        (self.root / key).write_bytes(data)
        proof.PIN[key] = sha256(data).hexdigest()
        self.assertEqual(proof.verify(self.grid, self.rows), {})
        self.runner.assert_not_called()

    def test_malformed_or_incomplete_replay_fails_closed(self):
        rows = self.rows
        for bad in (rows[:6], rows[6:], rows[::-1], rows+rows[:1], rows+[{"id": 19, "file": "elsewhere"}]):
            self.assertEqual(proof.verify(self.grid, bad), {})
        for i, row in enumerate(rows):
            for change in ({"id": True}, {"id": -1}, {"id": 19 if i != 6 else 13},
                           {"line": float(row["line"])}, {"actual": [False, *row["actual"][1:]]},
                           {"children": []}, {"declarations": ""}, {"context": {}}, {"expected": [0]},
                           {"error": ""}, {"native_error": False}, {"status": "unsupported"}):
                self.assertEqual(proof.verify(self.grid, rows[:i]+[row | change]+rows[i+1:]), {})
            for key in ("checks", "check_layout", "differences", "wpt_messages", "actual", "used_edges"):
                for j, value in enumerate(row.get(key, [])):
                    changed = deepcopy(rows)
                    if key == "checks":
                        changed[i][key][j]["authored"] += "0"
                    elif key == "differences":
                        changed[i][key][j]["ordinal"] += 1
                    elif key == "wpt_messages":
                        changed[i][key][j][1] += "!"
                    else:
                        changed[i][key][j] = value+1 if type(value) is int else "missing"
                    self.assertEqual(proof.verify(self.grid, changed), {})
        self.runner.assert_not_called()

    def test_each_control_requires_exact_native_answers(self):
        for i, (_, raw) in enumerate(answers()):
            for bad in (("error", raw), ("ok", "1"+raw), ("ok", raw[:-1]+"1"), ("ok", None)):
                values = answers()
                values[i] = bad
                self.runner.return_value = values
                self.assertEqual(proof.verify(self.grid, self.rows), {})
        for values in ([], None, answers()[:-1], answers()+[("ok", "")], [("ok",)]+answers()[1:]):
            self.runner.return_value = values
            self.assertEqual(proof.verify(self.grid, self.rows), {})
