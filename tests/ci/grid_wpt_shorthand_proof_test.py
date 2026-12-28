"""Conflict evidence requires the authored case, used tracks, boxes and CSSOM."""
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import shorthand_proof as proof


NAMED = "[a] auto [b] auto [c] / [d] auto [e] auto [f]"
AREAS = '"a b" "a b" / 50px 50px'
SINGLE = '"a b" 100px / 50px'
# Native answers by (authored value, number of Ahem children), not from
# the verifier's sizing or serialization code.
VALUES = {
    (NAMED, 3): ("[a] 50px [b] 50px [c]", "[d] 150px [e] 100px [f]", "none",
                 "[a] 50px [b] 50px [c] / [d] 150px [e] 100px [f]",
                 "0 0 800 100 0 0 150 50 150 0 100 50 0 50 150 50"),
    (AREAS, 3): ("100px 50px", "50px 50px", '"a b" "a b"', '"a b" 100px "a b" 50px / 50px 50px',
                 "0 0 800 150 0 0 50 100 50 0 50 100 0 100 50 50"),
    (SINGLE, 3): ("100px 50px", "50px 100px", '"a b"', "",
                  "0 0 800 150 0 0 50 100 50 0 100 100 0 100 50 50"),
    (SINGLE, 2): ("100px", "50px 100px", '"a b"', '"a b" 100px / 50px 100px',
                  "0 0 800 100 0 0 50 100 50 0 100 100"),
}
FLAGS = dict(space_width=50., line_height=50., vertical=False, vertical_rl=False, sideways=False)
CHILDREN = [dict(FLAGS, min_content=50., max_content=150., word_0=50., word_1=50.),
            dict(FLAGS, min_content=100., max_content=100., word_0=100.),
            dict(FLAGS, min_content=50., max_content=50., word_0=50.)]
CONTEXT = dict(width=800., em=50., ch=50.)
ALIGN = "justify-content:start;align-content:start;"


def cases():
    checks = [dict(id=0, file="unrelated.html")]
    for line, value in enumerate((NAMED, AREAS, SINGLE), 117):
        base = dict(file="grid-layout-properties.html", line=line, property="grid-template")
        decl = "display:grid;grid-template:" + value
        checks.append(dict(base, id=len(checks), kind="property", declarations="", expected=["present"],
                           status="passed", actual="present"))
        checks.append(dict(base, id=len(checks), kind="specified", declarations=decl, expected=[value],
                           status="passed", actual=value, context=CONTEXT.copy()))
        checks.append(dict(base, id=len(checks), kind="resolved", declarations=ALIGN+decl, expected=[value],
                           status="failed", actual=VALUES[value, 3][3], context=CONTEXT.copy(),
                           children=deepcopy(CHILDREN)))
    return checks


def native():
    runs = []
    for (value, n), (rows, columns, areas, serial, boxes) in VALUES.items():
        base = dict(declarations=ALIGN+"display:grid;grid-template:"+value, context=CONTEXT, children=CHILDREN[:n])
        answers = [
            ("geometry", "", boxes+" :"+("0 "*(8*(n+1)))),
            ("computed", "grid-template-areas", areas),
            ("computed", "grid-template", value),
            ("resolved", "grid-template-rows", rows),
            ("resolved", "grid-template-columns", columns),
            ("resolved", "grid-template", serial),
            ("resolved", "grid", serial),
        ]
        for kind, prop, actual in answers:
            runs.append((dict(base, kind=kind, property=prop), ("ok", actual)))
    return runs


class ShorthandTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.source = self.root / "grid-layout-properties.html"
        self.source.write_bytes(b"pinned-block")
        pin = patch.object(proof, "PIN", sha256(b"pinned-block").hexdigest())
        pin.start()
        self.addCleanup(pin.stop)
        self.queries, self.answers = map(list, zip(*native()))
        runner = patch.object(proof.protocol, "run", return_value=self.answers)
        self.runner = runner.start()
        self.addCleanup(runner.stop)

    def test_resolved_shorthands_and_representable_control(self):
        checks = cases()
        result = proof.verify(self.root, checks)
        self.assertEqual(checks, cases())
        self.runner.assert_called_once_with(self.queries)
        self.assertEqual(set(result), {3, 6, 9})
        for i, value in zip((3, 6, 9), (NAMED, AREAS, SINGLE), strict=True):
            item = result[i]
            self.assertEqual(item["rule"], "resolved-shorthand-longhands")
            self.assertEqual(item["specified_control"], i-1)
            self.assertEqual(item["authored"], value)
            self.assertEqual(tuple(item[k] for k in ("rows", "columns", "areas", "native_value")),
                             VALUES[value, 3][:4])
        self.assertEqual(result[9]["two_item_control"], '"a b" 100px / 50px 100px')

    def test_missing_or_drifted_source(self):
        self.source.write_bytes(b"pinned-block ")
        self.assertEqual(proof.verify(self.root, cases()), {})
        self.source.unlink()
        self.assertEqual(proof.verify(self.root, cases()), {})
        self.runner.assert_not_called()

    def test_missing_duplicates_and_order(self):
        for i in range(1, 10):
            for copies in (0, 2):
                rows = cases()
                rows[i:i+1] = [rows[i].copy() for _ in range(copies)]
                for j, c in enumerate(rows):
                    c["id"] = j
                self.assertEqual(proof.verify(self.root, rows), {})
        for i, value in ((0, 9), (1, True), (2, 2.), (9, 8)):
            rows = cases()
            rows[i]["id"] = value
            self.assertEqual(proof.verify(self.root, rows), {})
        self.runner.assert_not_called()

    def test_requires_exact_report_including_successful_empty_value(self):
        for i in range(1, 10):
            for key in cases()[i]:
                changed = cases()
                del changed[i][key]
                self.assertEqual(proof.verify(self.root, changed), {})
            for bad in (dict(native_error=True), dict(error=""), dict(expected=[]), dict(status="error"),
                        dict(property="grid"), dict(declarations="display:grid"), dict(actual="none"),
                        dict(line=float(cases()[i]["line"]))):
                changed = cases()
                changed[i].update(bad)
                self.assertEqual(proof.verify(self.root, changed), {})
        for bad in (dict(word_1=100), dict(sideways=0), dict(min_content=0)):
            changed = cases()
            changed[9]["children"][0].update(bad)
            self.assertEqual(proof.verify(self.root, changed), {})
        self.runner.assert_not_called()

    def test_every_probe_must_succeed_even_if_its_value_is_empty(self):
        for i, (_, raw) in enumerate(self.answers):
            for bad in (("error", raw), ("ok", raw+"1"), ("ok", None)):
                changed = self.answers.copy()
                changed[i] = bad
                self.runner.return_value = changed
                self.assertEqual(proof.verify(self.root, cases()), {})
        for wrong in ([], self.answers[:-1], self.answers+[("ok", "")]):
            self.runner.return_value = wrong
            self.assertEqual(proof.verify(self.root, cases()), {})
