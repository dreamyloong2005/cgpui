"""The reference's stretch is not an excuse for a wrong baseline fallback."""
from copy import deepcopy
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import grid_panels, justify_baseline_proof as proof


def fixture():
    # Both presentations include the three identical descender runs.
    silver, orange, black = [192]*3, [255, 165, 0], [0]*3
    common = [[0, 0, 102, 3, *silver], [99, 3, 3, 80, *silver],
              [0, 83, 102, 3, *silver], [0, 3, 3, 80, *silver],
              [73, 3, 10, 20, *black], [3, 3, 10, 20, *black],
              [53, 3, 4, 20, *orange], [33, 3, 4, 20, *orange], [13, 3, 4, 20, *orange],
              [89, 23, 10, 40, *black], [39, 23, 10, 40, *black], [49, 23, 8, 40, *orange],
              [65, 63, 10, 10, *black], [45, 63, 10, 10, *black], [55, 63, 2, 10, *orange],
              [89, 73, 10, 10, *black]]
    case = dict(proof.absolute_panel(), id=63, file=proof.TEST, line=89, reference=proof.REF, panel_index=1,
                expected_frame=[102, 86], expected_rectangles=common + [[3, 73, 10, 10, *black]])
    actual = common + [[69, 73, 10, 10, *black]]
    value = "102 86 86 : " + " ".join(str(v) for r in actual for v in r)
    return case | grid_panels.compare(case, value, [])


class JustifyBaselineProofTest(unittest.TestCase):
    def verify(self, case):
        before = deepcopy(case)
        with patch.object(proof, "_reviewed", return_value=True):
            result = proof.verify(Path(), [case])
        self.assertEqual(case, before)
        return result.get(case["id"])

    def test_full_paint_and_distinct_used_sizes(self):
        case = fixture()
        self.assertEqual(case["differing_pixels"], 200)
        result = self.verify(case)
        self.assertEqual(result["test_border_box"], [69, 73, 30, 10])
        self.assertEqual(result["reference_border_box"], [3, 73, 96, 10])

    def test_fit_alone_or_one_wrong_glyph_is_insufficient(self):
        # The old left-aligned 30px box differs by the same 200 pixels.
        case = fixture()
        case["actual"][-2][0] = 23
        case["actual"][-1][0] = 3
        case["first_difference"]["x"] = 23
        self.assertIsNone(self.verify(case))
        for field in ("actual", "expected_rectangles"):
            case = fixture()
            case[field][8][2] += 1
            self.assertIsNone(self.verify(case))

    def test_bad_or_incomplete_provenance(self):
        for edit in [dict(status="passed"), dict(actual=[]), dict(frame=[102, 86, 85]),
                     dict(differing_pixels=199), dict(error="native failure"), dict(children=[]),
                     dict(expected_frame=[96, 86]), dict(first_difference={})]:
            self.assertIsNone(self.verify(fixture() | edit))
        case = fixture()
        del case["children"][-1]["left"]
        self.assertIsNone(self.verify(case))
        with tempfile.TemporaryDirectory() as tmp:
            for source in (proof.TEST, proof.REF):
                path = Path(tmp) / source
                path.parent.mkdir(exist_ok=True, parents=True)
                path.write_bytes(b"changed")
            self.assertFalse(proof.verify(Path(tmp), [fixture()]))


if __name__ == "__main__":
    unittest.main()
