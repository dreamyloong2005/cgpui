"""Exact two-group baseline geometry and non-waiver of other differences."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import baseline_diagrams, float_baseline_proof as proof, protocol
from grid_wpt_support.corpus import CACHE


def css_pixels(rectangles):
    return [[x / 10, y / 10, w / 10, h / 10, *rgb] for x, y, w, h, *rgb in rectangles]


def paint(rectangles):
    return "ok", " ".join(str(n) for row in rectangles for n in row)


class FloatBaselineProofTest(unittest.TestCase):
    def test_sideways_glyph_and_group_edges_in_tenths(self):
        for mode, margin, width, x1, x2, ref in [
                ("horiz", 100, 1126, 844, 794, 788),
                ("vertical-lr", 155, 1174, 828, 842, 843),
                ("vertical-rl", 160, 1174, 1654, 1514, 1508)]:
            row = proof._input(mode, 1)
            native, widths = proof._rectangles(row, mode, None)
            target, _ = proof._rectangles(row, mode, margin)
            self.assertEqual(widths, [width, 1020])
            self.assertEqual(native[:11], target[:11])
            self.assertEqual(native[5][:4], [x1, 500, 192, 240])
            self.assertEqual(native[10][:4], [x1, 1060, 256, 320])
            self.assertEqual(native[15][:4], [x2, 1700, 384, 480])
            self.assertEqual(native[20][:4], [x2, 2500, 512, 640])
            self.assertEqual(target[20][:4], [ref, 2500, 512, 640])
            self.assertEqual(native, proof._rectangles(row, mode, width - 1020)[0])

    def setUp(self):
        self.rows, self.answers = [], []
        name = proof.filename("horiz")
        for i in range(2):
            row = proof._input("horiz", i)
            native, _ = proof._rectangles(row, "horiz", None)
            ref, _ = proof._rectangles(row, "horiz", 100 if i else 0)
            row.update(file=name, reference=name.replace(".html", "-ref.html"), line=45+6*i,
                       id=101+i, expected_rectangles=css_pixels(ref))
            row.update(baseline_diagrams.compare(row, css_pixels(native)))
            self.rows.append(row)
            self.answers.extend([paint(row["actual"]), paint(native)])

    def verify(self, rows, answers):
        before = deepcopy(rows)
        with patch.object(proof, "_source", return_value=([45, 51], 100, 47)), \
                patch.object(protocol, "run", return_value=answers):
            result = proof.verify(Path("."), rows)
        self.assertEqual(rows, before)
        return result

    def test_full_page_pair_and_raw_and_scaled_commands_required(self):
        rows, answers = self.rows, self.answers
        result = self.verify(rows, answers)
        self.assertEqual(set(result), {102})
        self.assertEqual(result[102]["grid_inset_px"], 10.6)
        self.assertEqual(result[102]["reference_inset_px"], 10)
        self.assertEqual(self.verify(rows[1:], answers), {})
        self.assertEqual(self.verify(rows, answers[:-1]), {})
        for i in range(len(answers)):
            for bad in (("error", "native error"), ("ok", answers[i][1].replace("128", "127", 1))):
                self.assertEqual(self.verify(rows, answers[:i] + [bad] + answers[i+1:]), {})
        for change in (dict(error="other"), dict(differing_pixels=1), dict(comparison_scale=1)):
            self.assertEqual(self.verify([rows[0], rows[1] | change], answers), {})

    def test_reject_unrelated_geometry_including_hidden_fills(self):
        for key in ("actual", "expected_rectangles"):
            rows = deepcopy(self.rows)
            rows[1][key][5][0] += 1
            rows[1].update(baseline_diagrams.compare(rows[1], rows[1]["actual"]))
            answers = self.answers[:2] + [paint(rows[1]["actual"]), self.answers[-1]]
            self.assertEqual(self.verify(rows, answers), {})
        rows = deepcopy(self.rows)
        rows[0]["children"][1]["padding_left"] += 1
        self.assertEqual(self.verify(rows, self.answers), {})

    @unittest.skipUnless((CACHE / "upstream/css/css-grid").is_dir(), "requires pinned WPT checkout")
    def test_both_panels_and_margin_extracted_from_reviewed_sources(self):
        grid = CACHE / "upstream/css/css-grid"
        for mode, margin in (("horiz", 100), ("vertical-lr", 155), ("vertical-rl", 160)):
            lines, value, line = proof._source(grid, mode)
            self.assertEqual((len(lines), value), (2, margin))
            self.assertGreater(line, 0)


if __name__ == "__main__":
    unittest.main()
