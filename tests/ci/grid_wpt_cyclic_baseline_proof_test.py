"""The natural baseline is constant, but percentage subject sizing is cyclic."""
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import corpus, cyclic_baseline_proof as proof

GRID = corpus.CACHE / "upstream" / corpus.GRID
# Independent physical x, y, width, height for container and three subjects.
ACTUAL = [
    [0, 0, 180, 80, 0, 34, 30, 30, 30, 48, 50, 20, 80, 0, 100, 80],
    [0, 0, 180, 84, 0, 0, 30, 42, 30, 64, 50, 20, 80, 0, 100, 80],
    [0, 0, 180, 80, 0, 0, 30, 40, 30, 44, 50, 20, 80, 0, 100, 80],
    [0, 0, 80, 180, 16, 0, 30, 30, 12, 30, 20, 50, 0, 80, 80, 100],
    [0, 0, 80, 200, 0, 0, 40, 50, 12, 50, 20, 50, 0, 100, 80, 100],
    [0, 0, 80, 200, 0, 0, 40, 50, 16, 50, 20, 50, 0, 100, 80, 100],
]
FIXED = {1: [0, 0, 180, 86, 0, 56, 30, 43, 30, 64, 50, 20, 80, 0, 100, 80],
         2: [0, 0, 180, 80, 0, 40, 30, 40, 30, 44, 50, 20, 80, 0, 100, 80]}


def source():
    lines = [""] * 93
    attrs = ("data-offset-x", "data-offset-y", "data-expected-width", "data-expected-height")
    for i, row in enumerate(ACTUAL):
        for j in range(3):
            start = 4 * (j+1)
            rect = FIXED.get(i, row)[start:start+4]
            lines[52+7*i+j] = " ".join(f'{k}="{n}"' for k, n in zip(attrs, rect, strict=True))
    return "\n".join(lines).encode()


def responses():
    answers = []
    for i in (1, 2):
        taller = ACTUAL[i].copy()
        taller[7] = 63 if i == 1 else 60
        natural = FIXED[i].copy()
        natural[7] = 30
        for row in (ACTUAL[i], ACTUAL[i], taller, natural, FIXED[i]):
            answers.append(("ok", " ".join(map(str, [*row, ":", *([0]*32)]))))
    return answers


class CyclicBaselineTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.grid = self.root / "css/css-grid"
        pin = {}
        for name in proof.PIN:
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            content = source() if name.endswith(proof.NAME) else name.encode()
            path.write_bytes(content)
            pin[name] = sha256(content).hexdigest()
        self.fake = patch.dict(proof.PIN, pin)
        self.fake.start()
        self.addCleanup(self.fake.stop)
        lines = proof._source(self.grid)
        self.cases = [dict(proof._panel(lines, i), id=i+11) for i in range(6)]
        runner = patch.object(proof.protocol, "run", return_value=responses())
        self.run_native = runner.start()
        self.addCleanup(runner.stop)

    def test_only_two_row_panels_disagree_with_size_based_participation(self):
        before = deepcopy(self.cases)
        result = proof.verify(self.grid, self.cases)
        self.assertEqual(self.cases, before)
        self.assertEqual(set(result), {12, 13})
        self.assertEqual([c["actual"] for c in self.cases], ACTUAL)
        self.assertEqual([[d["ordinal"] for d in c["differences"]] for c in self.cases],
                         [[], [1, 3], [1], [], [], []])
        self.assertEqual(self.cases[1]["wpt_messages"][1], [
            3, 'assert_equals: \n<div class="native" data-expected-height="43"></div>\nheight expected 43 but got 42'])
        probes = self.run_native.call_args.args[0]
        self.assertEqual(len(probes), 10)
        for i in (1, 2):
            evidence = result[i+11]
            self.assertEqual(evidence["rule"], "cyclic-first-baseline-size")
            self.assertEqual(evidence["controls"], [11, 14, 15, 16])
            self.assertEqual(evidence["row_height"], ACTUAL[i][3])
            self.assertEqual(evidence["participating_y"], FIXED[i][5])
            self.assertEqual(evidence["participating_subject_height"], FIXED[i][7])
            original, explicit, percent, natural, fixed = probes[5*i-5:5*i]
            self.assertEqual(original, {k: before[i][k] for k in (
                "kind", "property", "declarations", "context", "children")})
            self.assertEqual(original["children"][0]["height_percent"], 50)
            self.assertEqual(original["children"][0]["declarations"], "")
            self.assertEqual(original["children"][0]["vertical"], False)
            expected = deepcopy(original)
            expected["children"][0]["declarations"] = "align-self:safe self-start"
            self.assertEqual(explicit, expected)
            expected = deepcopy(original)
            expected["children"][0]["height_percent"] = 75
            self.assertEqual(percent, expected)
            del expected["children"][0]["height_percent"]
            self.assertEqual(natural, expected)
            css = original["declarations"].replace("minmax(0px, 1fr)", f"{FIXED[i][3]}px")
            self.assertEqual(fixed, dict(original, declarations=css))

    @unittest.skipUnless((GRID / proof.NAME).exists(), "pinned WPT cache unavailable")
    def test_real_authored_geometry_and_all_support_files(self):
        self.fake.stop()
        self.assertEqual(set(proof.verify(GRID, self.cases)), {12, 13})

    def test_missing_or_changed_source_inputs(self):
        for name in proof.PIN:
            path = self.root / name
            content = path.read_bytes()
            path.write_bytes(content + b" ")
            self.assertEqual(proof.verify(self.grid, self.cases), {})
            path.write_bytes(content)
        self.assertEqual(proof.verify(self.root, self.cases), {})
        # Even an updated digest cannot bless a different set of assertions.
        data = source().replace(b'data-offset-y="56"', b'data-offset-y="55"')
        (self.grid / proof.NAME).write_bytes(data)
        proof.PIN["css/css-grid/" + proof.NAME] = sha256(data).hexdigest()
        self.assertEqual(proof.verify(self.grid, self.cases), {})
        self.run_native.assert_not_called()

    def test_requires_all_six_exact_and_distinct_replays(self):
        cases = self.cases
        for invalid in (cases[1:], cases + cases[:1], cases[::-1], cases + [{"id": 12, "file": "other"}]):
            self.assertEqual(proof.verify(self.grid, invalid), {})
        for i, original in enumerate(cases):
            for edits in ({"id": True}, {"id": -1}, {"id": 12 if i != 1 else 11}, {"native_error": "error"},
                          {"actual": [False, *original["actual"][1:]]}, {"expected": [0]}, {"context": {}},
                          {"status": "unsupported"}, {"children": []}, {"declarations": ""}):
                changed = cases[:i] + [original | edits] + cases[i+1:]
                self.assertEqual(proof.verify(self.grid, changed), {})
            for key in ("actual", "used_edges", "checks", "check_layout", "differences", "wpt_messages"):
                for j, value in enumerate(original.get(key, ())):
                    changed = deepcopy(cases)
                    if key == "checks":
                        changed[i][key][j]["authored"] += "0"
                    elif key == "differences":
                        changed[i][key][j]["ordinal"] += 1
                    elif key == "wpt_messages":
                        changed[i][key][j][1] += "!"
                    else:
                        changed[i][key][j] = value+1 if type(value) is int else "missing"
                    self.assertEqual(proof.verify(self.grid, changed), {})
        self.run_native.assert_not_called()

    def test_all_native_probes_must_match_including_unused_edges(self):
        for i, (_, raw) in enumerate(responses()):
            for bad in (("error", raw), ("ok", "1"+raw[1:]), ("ok", raw[:-1]+"1"), ("ok", raw+" 0")):
                answers = responses()
                answers[i] = bad
                self.run_native.return_value = answers
                self.assertEqual(proof.verify(self.grid, self.cases), {})
        self.run_native.return_value = responses()[:-1]
        self.assertEqual(proof.verify(self.grid, self.cases), {})
