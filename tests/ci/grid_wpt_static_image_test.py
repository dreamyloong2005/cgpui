"""Controls for the replaced static-baseline overflow assessment."""
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import static_image_proof as proof


class StaticImage(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        image = self.root/proof.PNG
        image.parent.mkdir(parents=True)
        image.write_bytes(b"pixels")
        self.enterContext(patch.object(proof, "PNG_SHA", sha256(image.read_bytes()).hexdigest()))
        self.cases, pins = [], {}
        for key in proof.PIN:
            case, _, _ = proof.model(key)
            self.cases.append(dict(case, id=len(self.cases)))
            for name in (case["file"], case["reference"]):
                (self.root/name).write_bytes(name.encode())
            pins[key] = sha256((case["file"]+"\0"+case["reference"]).encode()).hexdigest()
        self.enterContext(patch.dict(proof.PIN, pins))

    def test_image_edges_and_viewport(self):
        for i, (x, y, ref_x, ref_y, count) in enumerate((
                (70, 65, 70, 66, 24), (70, 65, 70, 52, 232),
                (65, 70, 66, 70, 48), (65, 70, 60, 70, 200), (67, 56, 67, 52, 96))):
            case = self.cases[i]
            self.assertEqual(case["differing_pixels"], count)
            for key, a, b in (("actual", x, y), ("expected_rectangles", ref_x, ref_y)):
                cmds = case[key]
                self.assertEqual(len(cmds), 37)
                self.assertEqual(cmds[5], [a, b, 4, 1, 0, 0, 255])
                self.assertEqual(cmds[-1], [a+4, b+15, 4, 1, 0, 255, 0])
        before = deepcopy(self.cases)

        def controls(pairs):
            self.assertEqual(len(pairs), 11)
            for i, (query, commands) in enumerate(pairs):
                item, = query["children"]
                self.assertTrue(item["image_texels"])
                self.assertEqual(commands[-1][2:], [8, 16, -1, 1, 0])
                if i < 10:
                    self.assertIn(":unsafe " if i%2 else ":safe ", item["declarations"])
                    layer = self.cases[i//2]["expected_rectangles" if i%2 else "actual"][5]
                    self.assertEqual(commands[-1][:2], layer[:2])
                else:
                    self.assertEqual((item["cb_x"], item["cb_y"], commands[-1][1]), (-41, -12, 52))
            return True

        with patch.object(proof.overflow, "run_controls", controls):
            results = proof.verify(self.root, self.cases)
            self.assertEqual(set(results), set(range(5)))
            self.assertEqual(results[4]["imcb"], [56, 68])
            self.assertEqual(results[0]["original"], [65, 69])
        self.assertEqual(self.cases, before)
        with patch.object(proof.overflow, "run_controls", return_value=False):
            self.assertEqual(proof.verify(self.root, self.cases), {})

    def test_partial_or_altered_inputs_never_classified(self):
        case = self.cases[4]
        with patch.object(proof.overflow, "run_controls", return_value=True):
            for keys in (("context", "padding_top"), ("actual", 5, 1), ("expected_rectangles", 7, 6),
                         ("children", 0, "cb_y"), ("images", 0, "texels"), ("float_tile",),
                         ("line",), ("differing_pixels",), ("comparison_scale",)):
                edited = deepcopy(case)
                p = edited
                for key in keys[:-1]:
                    p = p[key]
                p[keys[-1]] = "000000" if keys[-1] == "texels" else -1
                self.assertEqual(proof.verify(self.root, [edited]), {})
            for updated in (dict(id=20), dict(file="elsewhere.html")):
                self.assertEqual(proof.verify(self.root, [case, case | updated]), {})
            for path in (case["file"], case["reference"], proof.PNG):
                source = self.root/path
                saved = source.read_bytes()
                source.write_bytes(saved+b" ")
                self.assertEqual(proof.verify(self.root, [case]), {})
                source.write_bytes(saved)
