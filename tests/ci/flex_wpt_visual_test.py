"""Visual evidence is a replay of native paint, never a human verdict."""
from copy import deepcopy
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import zlib

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import protocol, visual_gallery, visual_paint, visual_pixels, visual_review


class VisualInk(unittest.TestCase):
    def test_mask_and_overhang_survive_the_native_command_order(self):
        stream = "2 R 0 0 1 1 255 0 0 G 61 1 -1 0 2 1 0 0 255 ff80"
        png, info = visual_pixels.render([0, 0, 1, 1], stream)
        self.assertEqual(info["glyph_runs"], ["a"])
        row = 3*info["width"] + 1
        offset = row*info["padding"] + 1 + 3*(info["padding"] - 1)
        idat = png.index(b"IDAT") + 4
        data = zlib.decompress(png[idat:])
        self.assertEqual(data[offset:offset+6], bytes([0, 0, 255, 127, 0, 128]))

    def test_missing_ink_nonfinite_and_partial_streams_are_rejected(self):
        for stream in ["0", "1 G 61 1 0 0 2 2 0 0 0 ff", "1 R nan 0 1 1 1 1 1",
                       "1 R 0 0 1 1 255 255 255", "1 G 61 1 0 0 1 1 0 0 0 00",
                       "1 R 0 0 1 1 1 1 1 extra", "1 B -1 0 0 1 1 0 0 0"]:
            with self.subTest(stream=stream), self.assertRaises(ValueError):
                visual_pixels.render([0, 0, 1, 1], stream)

    def test_geometry_disagreement_and_tampered_png_do_not_become_evidence(self):
        item = dict(background="blue", label="", text_align="start")
        panel = dict(items=[item], axis="x", background="red", border=None)
        case = dict(kind="visual", review=dict(human_verdict=None, instructions="orange"),
                    panels=[panel], boxes=[dict(width=3, children=[dict(height=2)])])
        changed = deepcopy(case)
        changed["review"] = None
        self.assertEqual(list(visual_paint.requests(case)), list(visual_paint.requests(changed)))
        layout = "0 0 3 2 0 0 0 2"
        commands = " | 1 R 0 0 3 2 255 0 0"
        with patch.object(protocol, "run", return_value=[("ok", layout), ("ok", layout + commands)]):
            (info, png), = visual_review.capture([case])
        self.assertEqual(case["status"], "unsupported")
        self.assertIsNone(case["review"]["human_verdict"])
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            info["png"] = "case.png"
            path = root / info["png"]
            path.write_bytes(png)
            observed, = case["observations"]
            self.assertIn("data:image/png", visual_gallery._panel(observed, root, 1))
            path.write_bytes(png[:-1])
            with self.assertRaises(ValueError):
                visual_gallery._panel(observed, root, 1)
        changed_bounds = layout.replace("3", "4")
        with patch.object(protocol, "run", return_value=[("ok", layout), ("ok", changed_bounds + commands)]):
            with self.assertRaisesRegex(ValueError, "geometry diverged"):
                list(visual_review.capture([case]))


if __name__ == "__main__":
    unittest.main()
