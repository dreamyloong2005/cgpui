"""A geometry match is insufficient when a track or a thumb differs."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import geometry_scroll, protocol, reference_evidence


class OverlayInk(unittest.TestCase):
    def test_signed_empty_area_checks_ink_and_range(self):
        case = dict(kind="scroll", signed=True, box={"width": 60}, paint_scroll=True, indices=[0],
                    scroll_control=dict(size=[80, 80], fill=0x008080),
                    expected=[dict(target=0, axis=1, operation="max", value=0)])
        raw = "80 80 80 80 80 80 0 0 0 0|80 80 80 80 0 0|1 R 0 0 80 80 0 128 128"
        good = case | geometry_scroll.compare(case, [raw])
        self.assertEqual(good["status"], "passed")
        self.assertEqual(reference_evidence._method(good), "native-paint")
        self.assertEqual(protocol.requests(case), protocol.requests(dict(case, expected=[], scroll_control={})))
        for bad in (raw[:-1]+"7", raw.split("|")[0], raw.replace("0 0|1 R", "0 1|1 R"),
                    raw.replace("0 0 0 0|", "0 0 0 1|")):
            self.assertEqual(geometry_scroll.compare(case, [bad])["status"], "failed")
        for key in ("control_rectangles", "rectangles", "metrics", "theme", "control_sha256"):
            missing = deepcopy(good)
            del missing["scroll_ink"][key]
            self.assertEqual(reference_evidence._method(missing), "non-pixel")

    def test_thumb_follows_the_measured_line_height(self):
        case = dict(kind="scroll", paint_scroll=True, before={}, indices=[3], line_probe={},
                    scroll_control=dict(size=[400, 100], breaks=8),
                    expected=[dict(target=0, axis=1, operation="lines", value=8)])
        raw = ("400 100 400 160 400 100|400 100 400 160 0 60|2 R 392 0 8 100 240 240 240 "
               "R 392 0 8 62.5 128 128 128")
        probe = "0 0 0 20"
        good = case | geometry_scroll.compare(case, [raw, probe])
        self.assertEqual(good["status"], "passed")
        self.assertEqual(reference_evidence._method(good), "native-paint")
        for bad in (raw.replace("62.5", "63.5"), raw.replace("392", "391")):
            self.assertEqual(geometry_scroll.compare(case, [bad, probe])["status"], "failed")
        self.assertEqual(geometry_scroll.compare(case, [raw, "0 0 0 21"])["status"], "failed")
