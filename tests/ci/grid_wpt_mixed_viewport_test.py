"""The supplementary browser coordinates must not enter the native WPT verdict."""
from hashlib import sha256
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
import grid_mixed_baseline as probe


class MixedViewportTest(unittest.TestCase):
    def test_isolated_from_acceptance(self):
        support = ROOT / "scripts/dev/grid_wpt_support"
        for path in [support.parent / "grid_wpt.py", *support.glob("*.py")]:
            self.assertNotIn("grid_mixed_baseline", path.read_text(encoding="utf-8"))
        self.assertLessEqual(len(Path(probe.__file__).read_text(encoding="utf-8").splitlines()), 120)

    def test_only_pinned_pages_and_font(self):
        font = b"mock"
        with tempfile.TemporaryDirectory() as folder, patch.object(probe, "FONT", sha256(font).hexdigest()):
            grid = Path(folder)
            a, b = grid / "pair.html", grid / "pair-ref.html"
            source = probe.LINK.encode() + b"<div>source</div>"
            ref = probe.LINK.encode() + b"<div>reference</div>"
            a.write_bytes(source)
            b.write_bytes(ref)
            digest = sha256(source + b"\0" + ref).hexdigest()
            with patch.object(probe.mixed_baseline_proof, "PIN", {a.name: digest}):
                result = probe.pages(grid, font)
                self.assertEqual(list(result), [a.name, b.name])
                self.assertTrue(result[a.name].endswith("<div>source</div>"))
                self.assertTrue(result[b.name].endswith("<div>reference</div>"))
                self.assertEqual(a.read_bytes(), source)
                self.assertEqual(b.read_bytes(), ref)
                with self.assertRaises(ValueError):
                    probe.pages(grid, font + b"!")
                b.write_bytes(ref + b"!")
                with self.assertRaises(ValueError):
                    probe.pages(grid, font)

    def test_retains_offscreen_disagreement_and_rejects_bad_viewport(self):
        inputs = {"source": "<p>A</p>", "ref": "<p>B</p>"}
        data = [dict(file=name, viewport=[800, 600], inViewport=False, rs=[x, 106, 12, 22])
                for name, x in zip(inputs, (2, 77))]
        with patch.object(probe.subprocess, "run") as run:
            def output(rows):
                run.return_value.stdout = f"<body>{json.dumps(rows)}</body>".encode()
                return probe.measure(Path("browser"), inputs)
            self.assertEqual(output(data), data)
            for invalid in (data[1:], data[::-1], [data[0], data[1] | dict(viewport=[800, 800])]):
                with self.assertRaises(ValueError):
                    output(invalid)
            run.return_value.stdout = b"<body>no result</body>"
            with self.assertRaises(ValueError):
                probe.measure(Path("browser"), inputs)
