"""Independent image resources, forced vertical lines and fullwidth label placement."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, flows, flow_figure, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "needs pinned Flexbox sources")
class FigureControls(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.subjects = {}
        cls.folder, cls.rows = folder, inventory.inventory(folder, names)
        for name, row in cls.rows.items():
            if cases := flow_figure.collect(folder / name, row):
                cls.subjects[Path(name).stem], = cases

    def test_input_separation_and_relation(self):
        self.assertEqual(len(self.subjects), 6)
        for stem, case in self.subjects.items():
            name = stem + ".html"
            row, path = self.rows[name], self.folder / name
            self.assertEqual([case], flows.collect(path, row))
            self.assertEqual("flows", case["kind"])
            changed = dict(case, expected=None, reference_labels=[], reference=None)
            self.assertEqual(protocol.requests(changed), protocol.requests(case))
            bad = dict(row, references=[[case["reference"], "!="]])
            self.assertEqual(flow_figure.collect(path, bad)[0]["kind"], "unsupported")

    def test_row_reversal_changes_source_order_not_float_reference(self):
        case = self.subjects["css-flexbox-row"]
        reverse = self.subjects["css-flexbox-row-reverse"]
        self.assertEqual(case["expected"], reverse["expected"])
        self.assertNotEqual(case["colors"], reverse["colors"])
        self.assertIn("flex-flow:row-reverse", reverse["boxes"][0]["style"])
        frames = [[0, 0, 34, 94], [2, 2, 30, 45], [17, 2, 15, 45], [2, 2, 15, 45],
                  [2, 47, 30, 45], [17, 47, 15, 45], [2, 47, 15, 45]]
        self.assertEqual(flows.compare(case, [frames])["status"], "passed")
        self.assertGreater(flows.compare(reverse, [frames])["differing_pixels"], 0)
        self.assertEqual(flows.compare(reverse, [[frames[0], *frames[4:], *frames[1:4]]])["status"], "passed")

    def test_identical_green_ink_does_not_hide_swapped_labels(self):
        case = deepcopy(self.subjects["css-flexbox-test1"])
        frames = [[0, 0, 48, 144], [0, 0, 48, 48], [0, 48, 48, 48], [0, 96, 48, 48]]
        self.assertEqual(flows.compare(case, [frames])["status"], "passed")
        case["labels"].reverse()
        result = flows.compare(case, [frames])
        self.assertEqual(result["differing_pixels"], 0)
        self.assertEqual(result["status"], "failed")

    def test_grow_keeps_intrinsic_and_css_width_distinct(self):
        case = self.subjects["css-flexbox-img-expand-evenly"]
        for child in case["boxes"][0]["children"]:
            self.assertEqual((child["image_width"], child["width"]), (16, 48))
            self.assertIn("flex-grow:1", child["style"])
        actual = deepcopy(case["expected"])
        self.assertEqual(flows.compare(case, [actual])["status"], "passed")
        actual[2][2] -= 2
        self.assertEqual(flows.compare(case, [actual])["status"], "failed")

    def test_ratio_only_and_percentage_inputs_are_not_reference_sizes(self):
        case = self.subjects["aspect-ratio-intrinsic-size-007"]
        svg, = case["boxes"][0]["children"]
        self.assertTrue(svg["svg_ratio_only"])
        self.assertEqual(svg["image_width"], 7500)
        self.assertNotIn("width", svg)
        self.assertEqual(case["expected"][1][2:], [784, 392])
        case = self.subjects["flexbox-definite-cross-size-constrained-percentage"]
        box, = case["boxes"]
        row, = box["children"]
        self.assertTrue(box["flow_root"])
        self.assertEqual((box["height"], row["height_percent"]), (50, 50))
        self.assertEqual(row["children"][0]["image_height"], 60)
        self.assertEqual(case["expected"], [[0, 0, 25, 25]])
