"""Reject layer leaks, shifted label quads and stale scrollbars with correct geometry."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import evaluate, position_history_ink, position_text_viewport, reference_evidence


def run(case, *answers):
    data = dict(case, kind="position", paint_position=True)
    return dict(data, **evaluate.compare(data, [("ok", a) for a in answers]))


class PositionTextInk(unittest.TestCase):
    def test_negative_fill_must_not_hide_an_escaping_glyph(self):
        blank = dict(fill=-1, edge=-1)
        case = dict(comparison="empty-positioned-viewport", boxes=[dict(children=[dict(children=[{}])])],
                    expected=[], position_items=[blank, dict(blank, fill=0xff0000), dict(blank, text="X")],
                    position_controls=[])
        raw = "0 0 784 0 0 -40 10 20 0 -40 10 20|2 R 0 -40 10 20 255 0 0 G 58 1 0 -30 1 1 0 0 0 ff"
        good = run(case, raw)
        self.assertEqual(good["status"], "passed")
        self.assertEqual(reference_evidence._method(good), "native-paint")
        bad = run(case, raw.replace("-30", "-8"))
        self.assertEqual(good["actual"], bad["actual"])
        self.assertEqual(bad["position_ink"]["visible_pixels"], 1)
        self.assertEqual(bad["status"], "failed")
        del good["position_ink"]["unclipped_sha256"]
        self.assertEqual(reference_evidence._method(good), "non-pixel")

    def test_offscreen_masks_clip_at_pixel_boundary_not_at_word_start(self):
        stream = ["G 78 1 0 -1 1 2 0 0 0 ff80", "R 0 -1 4 2 255 0 0"]
        ink = list(position_text_viewport._clip(stream, [0., 0., 800., 600.]))
        self.assertEqual(ink[0].split()[-1], "0080")
        self.assertEqual(list(map(float, ink[1].split()[1:5])), [0, 0, 4, 1])
        with self.assertRaises(ValueError):
            list(position_text_viewport._clip([stream[0].replace("ff80", "0000")], [0., 0., 800., 600.]))

    def test_rotated_mask_is_independent_of_matching_legacy_and_flex_bounds(self):
        items = [dict(fill=-1, edge=-1), dict(fill=-1, edge=-1, text="x")]
        tree = dict(children=[{}])
        case = dict(comparison="legacy-vertical-label", boxes=[tree, tree], expected="x",
                    position_items=items, position_controls=deepcopy(items))
        box = "0 0 6 8 0 0 6 8"
        atlas = "2 8 6 atlas 1 0 3" + " G 78 1 0 0 2 1 0 0 0 ff80"*4
        ink = "1 G 78 1 2 0 1 2 0 0 0 ff80"
        good = run(case, box+"|"+ink, box, atlas)
        self.assertEqual(good["status"], "passed")
        bad = run(case, box+"|"+ink.replace("ff80", "80ff"), box, atlas)
        self.assertEqual(bad["actual"], good["actual"])
        self.assertEqual(bad["status"], "failed")
        with self.assertRaises(ValueError):
            run(case, box+"|"+ink, box, atlas, atlas)

    def test_scroll_range_and_thumb_must_both_follow_relayout(self):
        case = dict(expected=[400, 100, 8], comparison="positioned-scroll-reflow", kind="position",
                    paint_position=True, status="passed")
        metrics = "0 0 400 100 400 153.6 0 53.6"
        ink = "2 R 392 0 8 100 240 240 240 R 392 0 8 65.1 128 128 128"
        good = position_history_ink.compare(case, metrics, ink)
        self.assertTrue(good["match"] and good["metrics_match"])
        self.assertEqual(reference_evidence._method(dict(case, position_ink=good)), "native-paint")
        wrong = position_history_ink.compare(case, metrics, ink.replace("65.1", "66.1"))
        self.assertFalse(wrong["match"])
        stale = position_history_ink.compare(case, metrics.replace("0 53.6", "0 0"), ink)
        self.assertFalse(stale["metrics_match"])
        self.assertEqual(reference_evidence._method(dict(case, position_ink=stale)), "non-pixel")


if __name__ == "__main__":
    unittest.main()
