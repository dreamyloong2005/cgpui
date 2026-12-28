"""Independent form reftest controls and perturbations of native observations."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, flows, flow_forms, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "needs pinned Flexbox sources")
class FormControls(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.subjects = {}
        cls.folder, cls.rows = folder, inventory.inventory(folder, names)
        for name, row in cls.rows.items():
            if cases := flow_forms.collect(folder / name, row):
                cls.subjects[Path(name).stem] = cases

    def test_all_controls_and_input_only_transport(self):
        self.assertEqual(len(self.subjects), 10)
        self.assertEqual(sum(map(len, self.subjects.values())), 11)
        for name, cases in self.subjects.items():
            path = name + ".html"
            self.assertEqual(cases, flows.collect(self.folder / path, self.rows[path]))
            for case in cases:
                native = protocol.requests(case)
                self.assertTrue(native)
                self.assertEqual(protocol.requests(dict(case, expected=None, reference="ignored")), native)
            bad = dict(self.rows[path], references=[["/css/css-flexbox/wrong.html", "=="]])
            self.assertEqual(flow_forms.collect(self.folder / path, bad)[0]["kind"], "unsupported")

    def test_hidden_cross_size_and_marker_position(self):
        case, = self.subjects["checkbox-aspect-ratio-calc-height-in-flex"]
        test, control = [b["children"][0] for b in case["boxes"]]
        self.assertEqual((test["height_calc_percent"], test["height_calc_pixels"]), (50, 1))
        self.assertEqual(control["height_percent"], 50)
        self.assertIn("visibility:hidden", test["style"])
        frames = [[0, 0, 120, 20], [0, 0, 16, 8], [16, 0, 20, 20]]
        observed = [deepcopy(frames), frames]
        self.assertEqual(flows.compare(case, observed)["status"], "passed")
        observed[0][2][0] += 1
        self.assertEqual(flows.compare(case, observed)["status"], "failed")

    def test_slider_observes_thumb_and_track_even_for_matching_boxes(self):
        case, = self.subjects["flexitem-stretch-range"]
        parts = [b["children"][0].get("range_part", 0) for b in case["boxes"]]
        self.assertEqual(parts, [0, 1, 2] * 2)
        rect = [0, 0, 160, 200]
        frames = [[rect, rect], [rect, [76, 96, 8, 8]], [rect, [0, 98, 160, 4]]]
        self.assertEqual(flows.compare(case, frames * 2)["status"], "passed")
        frames[1][1][1] -= 1
        self.assertEqual(flows.compare(case, frames * 2)["status"], "failed")

    def test_choice_has_intrinsic_content_even_with_zero_height_parent(self):
        for name, (case,) in ((k, v) for k, v in self.subjects.items() if k.startswith("select-element")):
            test, control = case["boxes"]
            self.assertTrue(test["flex"] and control["block_host"])
            self.assertEqual(test["children"][0]["choice_multiple"], name.endswith("-multiple"))
            self.assertEqual(control["children"][0]["width_percent"], 100)
            frames = [[0, 0, 100, 2], [1, 1, 98, 0]]
            self.assertEqual(flows.compare(case, [frames] * 2)["status"], "failed")

    def test_fieldset_content_baseline_and_scroll(self):
        case, = self.subjects["fieldset-baseline-alignment"]
        row, *probes = case["boxes"]
        self.assertIn("group_legend_0", row["children"][1])
        self.assertEqual(len(probes), 3)
        self.assertTrue(all(p["measure_baseline"] and p["measure_text"] for p in probes))
        case, metric = self.subjects["fieldset-as-item-overflow"]
        self.assertTrue(case["boxes"][0]["children"][0]["scrollable_y"])
        self.assertEqual(metric["kind"], "scroll")

    def test_stretch_pairs_do_not_copy_control_sizing(self):
        case, = self.subjects["stretch-input-in-column"]
        children = [b["children"][0] for b in case["boxes"]]
        self.assertEqual(len(children), 12)
        self.assertEqual([c["editor_rows"] for c in children[:2]], [1, 2])
        self.assertIn("empty_button_em", children[2])
        self.assertNotIn("flex:1", children[0]["style"])
        self.assertIn("flex:1", children[6]["style"])
        for kind in ("checkbox", "radio"):
            case, = self.subjects[f"stretch-flex-item-{kind}-input"]
            row, col = [b["children"][0] for b in case["boxes"]]
            self.assertEqual((row["width_percent"], col["height_percent"]), (100, 100))
            self.assertIn(kind + "_em", row)
            self.assertEqual(flows.compare(case, case["expected"])["status"], "passed")
