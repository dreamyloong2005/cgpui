"""Visible and hidden text must survive the paint transport and comparison."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, inventory, flow_scroll, protocol, evaluate, reference_evidence
from flex_wpt_support.scroll_text_ink_stream import Panel


class ClipStream(unittest.TestCase):
    def test_fully_hidden_upload_is_still_checked(self):
        panel = Panel()
        valid = "1 C 0 0 0 0 G 30 1 0 4 1 1 0 0 0 ff"
        panel.read(valid, [{"text": "0", "fill": -1}])
        self.assertFalse(panel.commands)
        self.assertEqual(panel.words, ["0"])
        for bad in (valid[:-2]+"00", valid.replace(" 30 ", " 31 "), valid+" extra"):
            with self.assertRaises(ValueError):
                Panel().read(bad, [{"text": "0", "fill": -1}])


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "needs pinned Flexbox sources")
class ScrollLabels(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        cls.cases = [flow_scroll.collect(folder / name, rows[name])[0] for name in (
            "flex-child-percent-basis-resize-1.html", "percentage-heights-004.html",
            "position-fixed-001.html", "overflow-auto-001.html")]

    def test_independent_layout_and_paint(self):
        for case in self.cases:
            requests = protocol.requests(case)
            self.assertEqual(requests, protocol.requests(dict(case, expected=[], scroll_text_controls=[])))
            self.assertTrue(any(q.startswith("panel scroll_text ") for q in requests))
        self.assertTrue(protocol.requests(self.cases[-1])[1].startswith("relayout "))

    def test_hidden_last_digit_is_not_discarded(self):
        case = self.cases[0]
        bounds = [[0, 0, 100, 100]] * 2 + [[0, y*18, 8, 18] for y in range(20)]
        labels = [f"C 0 0 100 100 G {s.encode().hex()} 1 0 {i*18+1} 1 1 0 0 0 ff"
                  for i, s in enumerate(case["labels"])]
        raw = [" ".join(str(x) for box in cells for x in box) for cells in (bounds[:2]+bounds, bounds)]
        replies = [("ok", r) for r in raw] + [("ok", "0 "+r+"|20 "+" ".join(labels)) for r in raw]
        good = case | evaluate.compare(case, replies)
        self.assertEqual(good["status"], "passed")
        self.assertEqual(reference_evidence._method(good), "native-panel")
        for key in ("full_sha256", "visible", "clips", "control_glyph_runs"):
            partial = deepcopy(good)
            del partial["scroll_text_ink"][0][key]
            self.assertEqual(reference_evidence._method(partial), "non-pixel")
        replies[-1] = ("ok", replies[-1][1][:-2]+"80")
        bad = evaluate.compare(case, replies)
        self.assertEqual(bad["status"], "failed")
        panel, = bad["scroll_text_ink"]
        self.assertEqual(panel["actual_sha256"], panel["control_sha256"])
        self.assertNotEqual(panel["full_sha256"], panel["control_full_sha256"])
