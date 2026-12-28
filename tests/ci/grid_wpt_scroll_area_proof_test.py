"""Verify the single-auto padding edge without changing the strict results."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import corpus, scroll_area_proof as proof

GRID = corpus.CACHE / "upstream" / corpus.GRID


class ScrollAreaProof(unittest.TestCase):
    def test_padding_edges_and_track_counts(self):
        for rtl in (False, True):
            _, x, y, boxes, legacy, reach = proof._implicit(rtl, 3, 800)
            self.assertEqual((sum(x), sum(y), reach), (900, 600, [930, 630]))
            self.assertEqual(boxes[-4:], [-100 if rtl else 715, 515, 215, 115])
            self.assertEqual(legacy[-4:], [0 if rtl else 715, 515, 115, 115])
            _, _, _, extended, original, _ = proof._implicit(rtl, 2, 900)
            self.assertEqual(extended, original)
        for mode in ("auto-fit", "auto-fill"):
            _, _, _, boxes, legacy, reach = proof._repeat(mode, 100)
            self.assertEqual(boxes[-8:], [70, 0, 30, 5, 0, 0, 70, 5])
            self.assertEqual(legacy[-8:], [70, 0, 0, 5, 0, 0, 70, 5])
            self.assertEqual(reach, [100, 30])
            _, _, _, boxes, legacy, _ = proof._repeat(mode, 70)
            self.assertEqual(boxes, legacy)

    @unittest.skipUnless(all((GRID/name).exists() for name in proof.PIN), "requires cached WPT")
    def test_complete_replay_and_controls_required(self):
        for name, count in ((proof.IMPLICIT, 4), (proof.REPEAT, 2)):
            data = (GRID/name).read_bytes()
            self.assertEqual(list(proof.panels(name, data+b"\n")), [])
            panels = list(proof.panels(name, data))
            self.assertEqual(len(panels), count)
            for i, (panel, model, control) in enumerate(panels):
                query = dict(panel, id=i)
                before = deepcopy(query)
                probes = [*proof._controls(model), *proof._controls(control)]
                answers = [("ok", v) for _, v in probes]
                with patch.object(proof.protocol, "run", return_value=answers) as run:
                    results = proof.verify(GRID, [query])
                    self.assertIn(i, results)
                    self.assertNotEqual(results[i]["host_width"], results[i]["scroll_width"])
                    self.assertEqual(results[i]["control_width"], results[i]["control_scroll_width"])
                    run.assert_called_once_with([q for q, _ in probes])
                    for key in ("checks", "children", "actual", "differences", "wpt_messages",
                                "used_edges", "check_layout"):
                        self.assertFalse(proof.verify(GRID, [query | {key: query[key][:-1]}]))
                    wrong = deepcopy(query)
                    wrong["actual"][2] += 1
                    self.assertFalse(proof.verify(GRID, [wrong]))
                    self.assertFalse(proof.verify(GRID, [query | dict(native_error=True)]))
                    self.assertEqual(run.call_count, 1)
                    for n in range(6):
                        bad = answers.copy()
                        bad[n] = ("ok", bad[n][1]+" 0")
                        run.return_value = bad
                        self.assertFalse(proof.verify(GRID, [query]))
                    run.return_value = answers[:-1]
                    self.assertFalse(proof.verify(GRID, [query]))
                    self.assertEqual(query, before)
