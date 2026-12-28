"""A red uncovered half-square alone is insufficient conflict evidence."""
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import auto_margin_proof as proof


def replay(queries):
    answers = []
    for q in queries:
        box = q["children"][1]
        css = box["declarations"]
        horizontal = "justify-self:" in css
        length = box["width" if horizontal else "height"]
        origin = -50 if "unsafe end" in css else 30 if length == 20 and ":auto" in css else 0
        red = [50, 0, 50, 100] if horizontal else [0, 50, 100, 50]
        green = [origin, 0, length, 100] if horizontal else [0, origin, 100, length]
        if q["kind"] == "geometry":
            parts = [0, 0, 784, 100, *red, *green, ":", *([0]*24)]
        else:
            parts = [*red, 255, 0, 0, *green, 0, 128, 0]
        answers.append(("ok", " ".join(map(str, parts))))
    return answers


class OverflowTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        (self.root / "alignment").mkdir()
        self.cases = [proof.panel(name, i) for i, name in enumerate(proof.PIN)]
        pin = {}
        for c in self.cases:
            for key in ("file", "reference"):
                (self.root/c[key]).write_bytes(c[key].encode())
            data = (c["file"]+"\0"+c["reference"]).encode()
            pin[c["file"]] = sha256(data).hexdigest(), proof.PIN[c["file"]][1]
        fake = patch.dict(proof.PIN, pin)
        fake.start()
        self.addCleanup(fake.stop)

    def test_negative_and_positive_free_space_on_both_axes(self):
        before = deepcopy(self.cases)
        with patch.object(proof.protocol, "run", side_effect=replay) as runner:
            result = proof.verify(self.root, self.cases)
        self.assertEqual(len(runner.call_args.args[0]), 24)
        self.assertEqual([result[i]["axis"] for i in range(2)], ["inline", "block"])
        self.assertEqual(self.cases, before)
        self.assertTrue(all(x["status"] == "failed" and x["differing_pixels"] == 5000 for x in before))

    def test_requires_authored_values_reference_and_exact_commands(self):
        with patch.object(proof.protocol, "run") as runner:
            for replacement in ({"status": "passed"}, {"differing_pixels": 4999}, {"actual": []},
                                {"children": []}, {"expected_rectangles": []}, {"error": "unavailable"}):
                self.assertEqual(proof.verify(self.root, [self.cases[0] | replacement]), {})
            (self.root/self.cases[0]["reference"]).write_bytes(b"changed")
            (self.root/self.cases[1]["file"]).write_bytes(b"changed")
            self.assertEqual(proof.verify(self.root, self.cases), {})
            runner.assert_not_called()

    def test_all_geometry_and_paint_controls_are_required(self):
        def bad(queries):
            answers = replay(queries)
            answers[i] = ("ok", "0 0 0")
            return answers
        for i in range(24):
            with patch.object(proof.protocol, "run", side_effect=bad):
                self.assertEqual(set(proof.verify(self.root, self.cases)), {int(i < 12)})
        with patch.object(proof.protocol, "run", return_value=[]):
            self.assertEqual(proof.verify(self.root, self.cases), {})
