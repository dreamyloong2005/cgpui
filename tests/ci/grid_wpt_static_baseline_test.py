"""Static baseline evidence needs exact subject and container controls."""
from copy import deepcopy
from hashlib import sha256
from itertools import product
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import static_baseline_proof as proof


def triplet(vertical=False, external=False, small=False, last=False, start=0):
    models, _ = proof.panels(vertical, external, small, last)
    return [deepcopy(m) | dict(id=start+i) for i, m in enumerate(models)]


class StaticBaselineTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        (self.root/"abspos").mkdir()
        pin = {}
        for key in proof.PIN:
            stem = proof.PREFIX + key
            source, ref = stem+".html", stem+"-ref.html"
            (self.root/source).write_bytes(source.encode())
            (self.root/ref).write_bytes(ref.encode())
            pin[key] = sha256((source+"\0"+ref).encode()).hexdigest()
        fake = patch.dict(proof.PIN, pin)
        fake.start()
        self.addCleanup(fake.stop)

    def test_both_axes_edges_and_containing_blocks(self):
        cases, expected = [], {}
        for vertical, external, small, last in product((False, True), repeat=4):
            start = 1000 + len(cases)
            three = triplet(vertical, external, small, last, start)
            cases.extend(three)
            base, subject, opposite = three
            self.assertEqual([c["status"] for c in three], ["failed", "passed", "passed"])
            self.assertEqual(base["differing_pixels"], 64 if small else 96)
            if small and not external:
                continue
            left, right = (66, 62) if small else ((66, 90) if external else (74, 88))
            x, ref = (right, left) if last else (left, right)
            top = 67 if external else 70
            self.assertEqual(base["actual"][-1], [x, top, 6, 8, 0, 128, 128])
            self.assertEqual(base["expected_rectangles"][-1], [ref, top, 6, 8, 0, 128, 128])
            self.assertEqual(subject["actual"], base["actual"])
            self.assertEqual(opposite["actual"], base["expected_rectangles"])
            expected[start] = (x, ref, "block" if vertical else "inline")
        before = deepcopy(cases)
        evidence = proof.verify(self.root, cases[::-1])
        self.assertEqual(cases, before)
        self.assertEqual(len(expected), 12)
        self.assertEqual(set(evidence), set(expected))
        by_id = {c["id"]: c for c in cases}
        for index, entry in evidence.items():
            self.assertEqual(entry["rule"], "static-baseline-self-edge")
            self.assertEqual((entry["subject_x"], entry["container_x"], entry["axis"]), expected[index])
            for offset, key in enumerate(("subject_control", "container_control"), 1):
                control = by_id[index+offset]
                self.assertEqual(entry[key], {k: control[k] for k in ("id", "file", "line")})

    def test_local_overflow_cannot_be_proved_with_plain_self_controls(self):
        for vertical, last in product((False, True), repeat=2):
            group = triplet(vertical, False, True, last)
            self.assertEqual(proof.verify(self.root, group), {})
            # Padding-box start alignment is not this proof's claim either.
            test = group[0]
            test["actual"][-1][0] = 63
            test.update(proof.pixels.compare(test["actual"], test["expected_rectangles"]))
            self.assertEqual(proof.verify(self.root, group), {})

    def test_both_control_files_pinned_even_for_last_baseline(self):
        group = triplet(last=True)
        self.assertNotEqual(group[0]["file"], group[1]["file"])
        for i, key in product((0, 1), ("file", "reference")):
            path = self.root/group[i][key]
            original = path.read_bytes()
            path.write_bytes(original+b" ")
            self.assertEqual(proof.verify(self.root, group), {})
            path.unlink()
            self.assertEqual(proof.verify(self.root, group), {})
            path.write_bytes(original)
            self.assertEqual(set(proof.verify(self.root, group)), {0})

    def test_rejects_missing_or_ambiguous_evidence(self):
        group = triplet(vertical=True, last=True)
        for i in range(3):
            self.assertEqual(proof.verify(self.root, group[:i]+group[i+1:]), {})
            for change in (dict(id=9), dict(id=9, line=1), dict(id=9, float_tile=99)):
                self.assertEqual(proof.verify(self.root, group+[group[i] | change]), {})
            for invalid in (True, "3", None, group[(i+1) % 3]["id"]):
                altered = deepcopy(group)
                altered[i]["id"] = invalid
                self.assertEqual(proof.verify(self.root, altered), {})

    def test_requires_full_commands_layers_and_pixel_records(self):
        group = triplet(external=True, small=True)
        for i in range(3):
            for change in (dict(error="unavailable"), dict(first_difference={}), dict(status="skipped"),
                           dict(comparison_scale=2), dict(line=0), dict(float_tile=-1), dict(differing_pixels=1)):
                altered = deepcopy(group)
                altered[i].update(change)
                self.assertEqual(proof.verify(self.root, altered), {})
            for path in (("actual", -1, 0), ("actual", 0, 4), ("expected_rectangles", -1, 0),
                         ("expected_rectangles", 3, 2), ("children", 0, "width"), ("context", "shift_x")):
                altered = deepcopy(group)
                node = altered[i]
                for key in path[:-1]:
                    node = node[key]
                node[path[-1]] += 1
                self.assertEqual(proof.verify(self.root, altered), {})
            altered = deepcopy(group)
            altered[i]["children"][0]["declarations"] += ";margin-left:0"
            self.assertEqual(proof.verify(self.root, altered), {})
