"""Independent reference-scrollbar measurements and offset/client checks."""
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, geometry, layout_scroll_frames as frames, protocol
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
BOUNDS = "0 0 103 72:0 0 0 0 0 0 0 0"


def target():
    return dict(kind="geometry", context={}, property="scroll-frame", checks=[
        dict(index=0, key="width", attribute="data-expected-width", mode="offset", without_scrollbar=100),
        dict(index=0, key="height", attribute="data-expected-height", mode="offset", without_scrollbar=60)])


class ScrollbarFrameTest(unittest.TestCase):
    def test_script_calibration_does_not_read_target_and_resets_each_run(self):
        row = target()
        native_input = protocol.request(0, row)
        for _ in range(2):
            same = geometry.compare_bounds(row, "410 312 407 300;" + BOUNDS)
            self.assertEqual(same["status"], "passed")
            self.assertEqual([c["authored"] for c in row["checks"]], ["103", "72"])
        swapped = geometry.compare_bounds(row, "410 312 398 309;" + BOUNDS)
        self.assertEqual([d["actual"] for d in swapped["differences"]], [103, 72])
        self.assertEqual([c["value"] for c in row["checks"]], [112, 63])
        overlay = geometry.compare_bounds(row, "410 312 410 312;" + BOUNDS)
        self.assertEqual(len(overlay["differences"]), 2)
        self.assertEqual([c["value"] for c in row["checks"]], [100, 60])
        self.assertEqual(protocol.request(0, row), native_input)

    def test_malformed_frame_cannot_pass(self):
        for trace in ("", "3 4 4 1;", "4 3 0 3;", "4 3 2 -1;", "4 3 2;", "4 3 2 1 0;"):
            with self.assertRaises(ValueError):
                frames.calibrate(target(), trace + BOUNDS)
        partial = target()
        partial["checks"].pop()
        with self.assertRaises(ValueError):
            frames.calibrate(partial, "30 20 21 12;" + BOUNDS)

    def test_client_width_is_not_the_offset_width(self):
        row = target()
        row["context"]["read_client_width"] = True
        row["checks"] = [dict(index=0, mode="offset", key="width", attribute="data-expected-client-width", value=86)]
        self.assertEqual(geometry.compare_bounds(row, "86;" + BOUNDS)["status"], "passed")
        self.assertEqual(geometry.compare_bounds(row, "103;" + BOUNDS)["status"], "failed")
        for trace in ("104;" + BOUNDS, "86 2;" + BOUNDS, "86;", "86;0 0 nan 20", "86;0 0 inf 20"):
            with self.assertRaises(ValueError):
                frames.calibrate(row, trace)

    def test_unreviewed_scripts_and_non_scroll_overflow_rejected(self):
        with self.assertRaises(ValueError):
            frames._clip({"overflow-x": "scroll", "overflow-y": "auto"})
        with tempfile.TemporaryDirectory() as tmp:
            for name in frames.DIGESTS:
                path = Path(tmp) / name
                path.parent.mkdir(exist_ok=True)
                path.write_text('<script>checkLayout(".grid")</script>')
                row, = geometry.collect(Path(tmp), [name], object())[name]
                self.assertEqual(row["kind"], "unsupported")
                self.assertIn("unreviewed", row["reason"])

    @unittest.skipUnless((GRID / frames.MEASURE).exists() and cascade.browser_path(), "requires WPT and Chromium")
    def test_gutters_do_not_replace_width_keywords_or_fixed_sizes(self):
        document = geometry.collect(GRID, frames.DIGESTS, cascade.browser_path())
        intrinsic = document[frames.INTRINSIC]
        self.assertEqual(len(intrinsic), 2)
        for row, keyword in zip(intrinsic, ("min-content", "max-content"), strict=True):
            self.assertTrue(row["context"]["read_client_width"])
            self.assertIn("inline-size:" + keyword, row["declarations"])
            self.assertNotIn("width", row["context"])
        fixed, = document[frames.FIXED]
        self.assertEqual(len(fixed["children"]), 4)
        for child in fixed["children"]:
            self.assertEqual((child["width"], child["height"]), (50, 50))
            self.assertTrue(frames.CLASSIC.items() <= child.items())
        self.assertIn("template", fixed["children"][-1])
        self.assertEqual(len(document[frames.MEASURE]), 16)
        dynamic = [r for r in document[frames.MEASURE] if r["property"] == "scroll-frame"]
        self.assertEqual(len(dynamic), 8)
        for row in dynamic:
            self.assertEqual(row["context"]["measure_min_height"], 300)
            before = protocol.request(0, row)
            for c in row["checks"]:
                if "without_scrollbar" in c:
                    c["without_scrollbar"] += 5
                c.update(value=39, authored="39")
            self.assertEqual(protocol.request(0, row), before)


if __name__ == "__main__":
    unittest.main()
