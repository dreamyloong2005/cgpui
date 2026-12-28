"""Negative controls for the non-replaced, local Grid static overflow proof."""
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import static_overflow_proof as proof


def replay(queries):
    """Independently reconstruct raw frame commands for each probe."""
    raw = []
    for q in queries:
        css, ctx = q["declarations"], q["context"]
        child, = q["children"]
        item = child["declarations"]
        value, = [s.split(":")[1] for s in item.split(";") if "-self:" in s]
        if value not in ("safe self-start", "safe self-end", "baseline", "last baseline"):
            raise AssertionError(f"unexpected probe {value}")
        end = value in ("safe self-end", "last baseline")
        if ctx["height"] == 2:
            border = (10, 6)
            x = 70 if "align-items:center" in css else 60
            y = 65 if child["height"] == 6 else 67 if end else 66
        else:
            border = (6, 10)
            y = 70
            if child["width"] == 6:
                x = 65 if "justify-items:center" in css else 63
            else:
                from_left = ("direction:ltr" in item or "horizontal-tb" in item or "justify-items:center" in css)
                x = 67 if from_left == end else 66
        w, h = border
        values = [64, 64, w, h, 255, 255, 0, 64, 64, w, 1, 0, 0, 0,
                  64+w-1, 65, 1, h-2, 0, 0, 0, 64, 64+h-1, w, 1, 0, 0, 0,
                  64, 65, 1, h-2, 0, 0, 0, x, y, child["width"], child["height"], 0, 128, 128]
        raw.append(("ok", " ".join(map(str, values))))
    return raw


class StaticOverflowTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        (self.root/"abspos").mkdir()
        self.checks = []
        pin = {}
        for key, (first, last, _) in proof.PIN.items():
            names = proof._files(key)
            for name in names:
                (self.root/name).write_bytes(name.encode())
            pin[key] = first, last, sha256("\0".join(names).encode()).hexdigest()
            models, _ = proof.model(key)
            for c in models:
                self.checks.append(deepcopy(c) | dict(id=5*len(self.checks)+1))
        fake = patch.dict(proof.PIN, pin)
        fake.start()
        self.addCleanup(fake.stop)

    def test_full_control_matrix(self):
        before = deepcopy(self.checks)
        with patch.object(proof.protocol, "run", side_effect=replay) as runner:
            result = proof.verify(self.root, self.checks[::-1])
        self.assertEqual(self.checks, before)
        self.assertEqual(len(result), 20)
        queries, = runner.call_args.args
        self.assertEqual(len(queries), 80)
        for offset in range(0, len(queries), 8):
            styles = [q["children"][0]["declarations"] for q in queries[offset:offset+8]]
            for index, value in enumerate(("safe self-start", "baseline", "safe self-end", "last baseline")):
                self.assertTrue(all("-self:"+value in s for s in styles[index*2:index*2+2]))
        for i in range(0, len(self.checks), 4):
            start, first, end, last = self.checks[i:i+4]
            self.assertEqual([c["status"] for c in (start, end)], ["passed", "passed"])
            self.assertEqual(first["actual"], last["actual"])
            self.assertEqual([first["differing_pixels"], last["differing_pixels"]], [16, 48])
            for c, control in ((first, start), (last, end)):
                self.assertEqual(c["status"], "failed")
                e = result[c["id"]]
                self.assertEqual(e["rule"], "static-baseline-overflow-limit")
                self.assertEqual(e["start_control"], start["id"])
                self.assertEqual(e["end_control"], end["id"])
                self.assertEqual(c["expected_rectangles"], control["actual"])
                self.assertEqual(e["aligned"], 63 if start["actual"][-1][0] == 62 else 65)
                self.assertEqual(e["original_and_limit"], [65, 69])
                self.assertEqual(e["static_and_imcb"], [66, 68])
            fit = {result[c["id"]]["fitting_subject_1px"] for c in (first, last)}
            self.assertEqual(fit, {66, 67})

    def test_all_four_pins_required(self):
        with patch.object(proof.protocol, "run") as runner:
            for name in proof._files(next(iter(proof.PIN))):
                path = self.root/name
                original = path.read_bytes()
                path.write_bytes(original+b" ")
                self.assertEqual(proof.verify(self.root, self.checks[:4]), {})
                path.unlink()
                self.assertEqual(proof.verify(self.root, self.checks[:4]), {})
                path.write_bytes(original)
            runner.assert_not_called()

    def test_every_case_is_required_unchanged(self):
        group = self.checks[-4:]
        with patch.object(proof.protocol, "run") as runner:
            for i in range(4):
                self.assertEqual(proof.verify(self.root, group[:i]+group[i+1:]), {})
                for change in (dict(id=0), dict(id=0, line=-1), dict(id=0, float_tile=100)):
                    self.assertEqual(proof.verify(self.root, group+[group[i] | change]), {})
                for change in (dict(id=True), dict(id=group[i-1]["id"]), dict(comparison_scale=True),
                               dict(first_difference={}), dict(status="skipped"), dict(error="unexpected"),
                               dict(differing_pixels=1), dict(line=0), dict(reference="outside.html")):
                    altered = deepcopy(group)
                    altered[i].update(change)
                    self.assertEqual(proof.verify(self.root, altered), {})
                for path in (("actual", 2, 0), ("expected_rectangles", -1, 1), ("children", 0, "width"),
                             ("context", "padding_top"), ("actual", 5, 4), ("context", "shift_x")):
                    altered = deepcopy(group)
                    node = altered[i]
                    for part in path[:-1]:
                        node = node[part]
                    node[path[-1]] += 1
                    self.assertEqual(proof.verify(self.root, altered), {})
                altered = deepcopy(group)
                altered[i]["children"][0]["declarations"] += ";margin-left:0"
                self.assertEqual(proof.verify(self.root, altered), {})
            runner.assert_not_called()

    def test_native_mismatch_failure_truncation_and_extra_commands(self):
        group = self.checks[:4]
        with patch.object(proof.protocol, "run", side_effect=replay) as runner:
            self.assertEqual(len(proof.verify(self.root, group)), 2)
        answers = replay(runner.call_args.args[0])
        for i in range(8):
            for replacement in (("error", answers[i][1]), ("ok", answers[i][1]+" 0"),
                                ("ok", "0"+answers[i][1][2:]), answers[i ^ 1]):
                altered = answers.copy()
                altered[i] = replacement
                with patch.object(proof.protocol, "run", return_value=altered):
                    self.assertEqual(proof.verify(self.root, group), {})
        for responses in ([], answers[:-1], answers+answers):
            with patch.object(proof.protocol, "run", return_value=responses):
                self.assertEqual(proof.verify(self.root, group), {})


if __name__ == "__main__":
    unittest.main()
