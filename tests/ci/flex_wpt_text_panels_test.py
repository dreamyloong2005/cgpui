"""Independent controls: hidden widths, single-line probes and order changes."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import corpus, inventory, protocol, reference, reference_text_controls, reference_text_panels


class Controls(unittest.TestCase):
    def test_hidden_fail_text_must_not_escape(self):
        plan = dict(side="solid", width=200, height=60)
        frames = [[[0, 0, 200, 60], [0, 40, 200, 20]], [[0, 0, 50, 20]]]
        self.assertEqual(reference_text_controls.compare(dict(expected=[plan]), frames)["status"], "passed")
        frames[0][1][1] += 1
        with self.assertRaises(ValueError):
            reference_text_controls.compare(dict(expected=[plan]), frames)

    def test_collapse_preserves_original_group_height(self):
        case = dict(expected=[dict(side="collapsed", visible=[1], target=[1])])
        zero = [0, 0, 0, 0]
        panel = [[0, 0, 40, 50], [0, 0, 20, 20], zero]
        control = [*deepcopy(panel), [0, 0, 0, 30]]
        self.assertEqual(reference_text_controls.compare(case, [panel, control])["status"], "passed")
        panel[0][3] -= 1
        self.assertEqual(reference_text_controls.compare(case, [panel, control])["status"], "failed")
        control[-1][2] = 1
        with self.assertRaises(ValueError):
            reference_text_controls.compare(case, [panel, control])

    def test_identical_widths_cannot_hide_wrong_order(self):
        case = dict(expected=[dict(side="order", flex=True, words=["a", "c", "b"], target=["a", "b", "c"])])
        a, b, c = [[x, 0, 10, 12] for x in (0, 10, 20)]
        frames = [[[0, 0, 100, 12], a, c, b], [a], [a], [a]]
        self.assertEqual(reference_text_controls.compare(case, frames)["status"], "passed")
        frames[0][-2:] = [b, c]
        with self.assertRaises(ValueError):
            reference_text_controls.compare(case, frames)

    @unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
    def test_actual_layout_never_receives_the_comparison_plan(self):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        cases = {}
        with patch.object(reference_text_panels, "defaults", return_value=("Example", 16)):
            for name, row in rows.items():
                if reference_text_panels.TARGET.fullmatch(name) and name not in (
                        "multiline-column-max-height.html", "css-box-justify-content.html"):
                    case, = reference.collect(folder / name, row, object())
                    self.assertEqual(case["kind"], "reftest", name)
                    self.assertEqual(protocol.requests(case), protocol.requests(dict(case, expected=["modified"])))
                    cases[name] = case
        self.assertEqual(len(cases), 6)
        subject = cases["flexbox-sizing-vert-002.xhtml"]["boxes"][5]
        self.assertTrue(subject["shrink_to_fit"])
        self.assertEqual((subject["min_width"], subject["max_width"]), (30, 5))
        self.assertNotIn("width", subject)
        self.assertIn("flex:1", cases["auto-height-with-flex.html"]["boxes"][0]["children"][1]["style"])
        self.assertIn("text_anonymous", cases["flexbox-anonymous-items-001.html"]["boxes"][0]["children"][0])
        self.assertIn("order:2", cases["flexbox-order-only-flexitems.html"]["boxes"][0]["children"][0]["children"][0]["style"])
