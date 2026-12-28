"""Interactive source, trigger, coverage and pending-verdict guards."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, manual_gallery, manual_review, manual_trace


class Traces(unittest.TestCase):
    def test_trigger_is_unrounded_host_excluding_image_padding(self):
        case = dict(property="order", target=1, duration=4000, box=dict(children=[{"style": "order:0"}]),
                    ink=[[-1, 0], [-1, 0]], end="-1", status="unsupported", review=dict(human_verdict=None))
        times = [-1, *manual_trace.times(case), 4001]
        rows = [str(t) + " 0 0 0 0 16.25 10.5 4 0 2 2 | 1 R 4 0 2 2 1 2 3" for t in times]
        images = {}
        case.update(request=manual_trace.request(case), **manual_trace.decode(case, "\n".join(rows), images))
        for f in manual_gallery.verify(case, images)["frames"]:
            self.assertEqual(f["hit"], [8, 8, 16.25, 10.5])
            self.assertEqual(f["bounds"], [4, 0, 2, 2])
        self.assertIsNone(case["review"]["human_verdict"])

    def test_incomplete_or_substituted_paint_is_not_replayable(self):
        case = dict(property="height", target=1, duration=10, box=dict(children=[{}]), ink=[[-1, 0], [-1, 0]],
                    end="2", status="unsupported", review=dict(human_verdict=None))
        rows = [str(t) + " 0 2 0 0 2 2 0 0 2 2 | 1 R 0 0 2 2 1 2 3" for t in [0, 10, 20]]
        images = {}
        with self.assertRaises(ValueError):
            manual_trace.decode(case, "\n".join(rows[1:]), images)
        case.update(request=manual_trace.request(case), **manual_trace.decode(case, "\n".join(rows), images))
        self.assertTrue(manual_gallery.verify(case, images)["loop"])
        self.assertIsNone(case["review"]["human_verdict"])
        case["commands"][0] = "1 R 0 0 2 2 255 0 0"
        with self.assertRaisesRegex(ValueError, "image does not replay"):
            manual_gallery.verify(case, images)


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Manual(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cases = manual_review.inputs(folder, inventory.inventory(folder, names), "Example", 16)
        cls.cases = {c["file"].split("interactive_")[-1]: c for c in cases}

    def test_control_paint_and_instructions_cannot_drive_transition(self):
        self.assertEqual(len(self.cases), 8)
        for case in self.cases.values():
            self.assertIsNone(case["review"]["human_verdict"])
            self.assertEqual(case["status"], "unsupported")
            if case["property"] == "height":
                continue
            self.assertEqual(case["controls"].count("<div>"), 2)
            self.assertNotIn(":hover", case["controls"])
            self.assertNotIn("<script", case["controls"])
            changed = deepcopy(case)
            changed["controls"] = changed["review"] = None
            self.assertEqual(manual_trace.request(case), manual_trace.request(changed))
            self.assertIn(1, manual_trace.times(case))
            self.assertIn(1001, manual_trace.times(case))

    def test_instant_instructions_do_not_override_authored_transitions(self):
        shrink = self.cases["flex-shrink-transitions-invalid.html"]
        shorthand = self.cases["flex-transitions.html"]
        for case in (shrink, shorthand):
            self.assertIn("instantaneously", case["review"]["instructions"])
            self.assertEqual(manual_trace.times(case)[-1], 4000)
        self.assertEqual(shrink["end"], "0")
        self.assertEqual(shorthand["end"], "0 1 100%")
        self.assertEqual(self.cases["order-transitions-2.html"]["duration"], 10000)

    def test_height_animates_the_content_not_its_flex_item(self):
        case = self.cases["css-flexbox-height-animation-stretch.html"]
        self.assertEqual(manual_trace.times(case)[::50], [0, 500, 1000])
        self.assertEqual(case["target"], 2)
        for i, child in enumerate(case["box"]["children"]):
            self.assertNotIn("height", child)
            self.assertEqual(child["children"][0]["height"], 100 if not i else 50)


if __name__ == "__main__":
    unittest.main()
