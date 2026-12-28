"""Demand exact independent baseline witnesses for Ahem and platform fonts."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import dominant_baseline_proof as proof, dominant_baseline_labels as labels


class DominantBaselineProof(unittest.TestCase):
    def test_first_reflow_is_not_a_central_baseline(self):
        name = next(iter(proof.AHEM))
        ahem = proof.AHEM[name]
        spec = proof.paint(ahem, .2)
        self.assertEqual([r[0] for r in spec], [2, 12, 22, 0, 32, 32])
        self.assertEqual([r[0] for r in proof.paint(ahem, .5)], [5, 15, 25, 0, 35, 35])
        for config in proof.AHEM.values():
            record = proof.expected(config)
            case = dict(record, file=name, status="failed", id=66, line=1)
            self.assertTrue(proof.check_ahem(case, config))
            for field in ("actual", "backdrop", "expected_rectangles", "children", "context", "first_difference"):
                self.assertFalse(proof.check_ahem(case | {field: []}, config))
            altered = deepcopy(case)
            altered["actual"][-1][0] += .0001
            self.assertFalse(proof.check_ahem(altered, config))
        self.assertEqual(proof.expected(ahem)["differing_pixels"], 150)

    def test_wrong_digest_and_native_error_block_classification(self):
        name = next(iter(proof.AHEM))
        case = dict(proof.expected(proof.AHEM[name]), file=name, status="failed", id=66, line=1)
        self.assertFalse(proof.verify(Path(), [case]))
        with patch.object(proof, "_reviewed", return_value=True):
            self.assertTrue(proof.verify(Path(), [case]))
            for change in (dict(status="passed"), dict(native_error=True), dict(error="missing trace")):
                self.assertFalse(proof.verify(Path(), [case | change]))

    def test_exact_offsets_not_just_number_of_failures(self):
        # Synthetic system face: advance 2em, height 1em, ascent 0.75em.
        metrics = {em: (2*em, em, .75*em) for em in (20, 30, 16)}
        boxes = labels.rectangles(metrics, central=False)
        self.assertEqual(boxes[4::4], [120, 107.5, 125, 20, 37.5, 41])
        self.assertEqual(labels.rectangles(metrics, central=True)[4::4], [120, 105, 126, 20, 35, 42])
        answers = [("ok", f"{2*em} {em} {.75*em}") for em in (20, 30, 16) for _ in range(2)]
        checks = [dict(index=i, key="x", value=x, attribute="data-offset-x", authored=str(x),
                       line=60+i, mode="offset", adjust=0)
                  for i, x in enumerate((120, 105, 126, 20, 35, 42), 1)]
        missed = [(1, 108), (2, 125), (4, 38), (5, 41)]
        case = dict(labels._tree(), file=labels.TEST, line=60, checks=checks, status="failed", id=13, actual=boxes,
                    check_layout=["passed", "failed", "failed"]*2,
                    differences=[dict(checks[i], ordinal=i, actual=x) for i, x in missed],
                    wpt_messages=[[i, "wrong offset"] for i, _ in missed])
        with patch.object(proof, "_reviewed", return_value=True), \
                patch.object(labels.protocol, "run", return_value=answers) as run:
            before = deepcopy(case)
            self.assertEqual(proof.verify(Path(), [case])[13]["alphabetic_offsets"], [120, 108, 125, 20, 38, 41])
            self.assertEqual(case, before)
            for query in run.call_args.args[0]:
                self.assertEqual(query["kind"], "font-line-metrics")
                self.assertNotIn("children", query)
                self.assertNotIn("declarations", query)
            for field in ("used_edges", "check_layout", "wpt_messages", "checks", "differences"):
                self.assertFalse(proof.verify(Path(), [case | {field: case[field][:-1]}]))
            altered = deepcopy(case)
            altered["actual"][8] += .01  # Same rounded offset, wrong underlying box.
            self.assertFalse(proof.verify(Path(), [altered]))
            for bad in (("error", "failed"), ("ok", "0 10 8"), ("ok", "40 20 14")):
                run.return_value = [bad] + answers[1:]
                self.assertFalse(proof.verify(Path(), [case]))

    def test_space_evenly_evidence_includes_float_and_raster_coordinates(self):
        cfg = next(p for p in proof.AHEM.values() if p.evenly)
        row = proof.expected(cfg)
        self.assertEqual(row["actual"][-1][0], 70.6666718)
        self.assertEqual(row["coverage"][-1][0], 71)
        self.assertEqual(row["differing_pixels"], 130)
        row["coverage"][-1][0] -= 1
        self.assertFalse(proof.check_ahem(row, cfg))


if __name__ == "__main__":
    unittest.main()
