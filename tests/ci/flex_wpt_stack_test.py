"""Paint and text commands, not guesses based on the test item's final coordinates."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, flow_stack, inventory, protocol, reference_labels
from flex_wpt_support.flow_stack_text import _commands


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class StackReferences(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)

        def css(fixtures, _browser):
            fixtures[0]["nodes"][0]["default_family"] = "Example"
            return [[{"padding-left": "16px"}]]

        cls.cases = {}
        with patch.object(reference_labels, "computed_styles", side_effect=css):
            browser = object()
            for name, row in rows.items():
                if flow_stack.TARGET.fullmatch(name):
                    cls.cases[Path(name).stem], = flow_stack.collect(folder/name, row, browser)

    def test_requests_never_send_ink_expectations_or_identifiers(self):
        self.assertEqual(len(self.cases), 7)
        for case in self.cases.values():
            self.assertIn(case["kind"], ("paint", "stack"))
            changed = dict(deepcopy(case), expected=[], computed="", images=[], name="", reference="")
            self.assertEqual(protocol.requests(case), protocol.requests(changed))

    def test_display_transition_including_contents_keeps_live_siblings(self):
        for variant in ("003", "004"):
            case = self.cases["flex-item-z-ordering-" + variant]
            self.assertTrue(protocol.requests(case)[0].startswith("stack display "))
            self.assertEqual([item["margin_left"] for item in case["boxes"][0]["children"]], [0, -100])
            template = "784 100 2 - 0 0 100 100 {} - 0 0 100 100 {}"
            good = template.format(16711680, 32768)
            bad = template.format(32768, 16711680)
            self.assertEqual(flow_stack.compare(case, [good])["status"], "passed")
            self.assertEqual(flow_stack.compare(case, [bad])["differing_pixels"], 10000)

    def test_cousin_order_and_unavailable_image_boxes(self):
        case = self.cases["flex-item-z-ordering-001"]
        self.assertEqual([v[-1] for v in case["expected"][:4]], [16416882, 8388736, 16753920, 32768])
        self.assertTrue(case["boxes"][1]["children"][0]["children"][0]["pending_image"])
        first = ["0 0 50 50 16416882", "25 25 50 25 8388736", "50 0 50 50 16753920", "25 0 50 25 32768"]
        blocks = "784 50 4 - " + " - ".join(first)
        images = "784 50 8" + "".join(" - " + r + " @ " + r.rsplit(" ", 1)[0] + " 0" for r in first)
        self.assertEqual(flow_stack.compare(case, [blocks, images])["status"], "passed")
        self.assertEqual(flow_stack.compare(case, [blocks, blocks])["status"], "failed")
        first[1], first[2] = first[2], first[1]
        wrong = "784 50 4 - " + " - ".join(first)
        self.assertEqual(flow_stack.compare(case, [wrong, images])["status"], "failed")

    def test_floated_text_control_rejects_swapped_or_off_center_labels(self):
        case = self.cases["flexible-order"]
        probes = ["0 0 10 20"] * 3
        raw = ("600 20 7 - 0 0 600 20 13421772 - 0 0 200 20 255 B 95 0 10 20 0 "
               "- 200 0 200 20 16711680 A 295 0 10 20 0 - 400 0 200 20 0 C 495 0 10 20 16777215")
        self.assertEqual(flow_stack.compare_layout(case, [raw, *probes])["status"], "passed")
        with self.assertRaises(ValueError):
            flow_stack.compare(case, [raw, *probes])
        for change in ("B 96", "A 95"):
            self.assertEqual(flow_stack.compare_layout(case, [raw.replace("B 95", change), *probes])["status"], "failed")

    def test_positioned_runs_paint_on_top_even_after_reordering(self):
        case = self.cases["flexbox-items-as-stacking-contexts-002"]
        metrics = [(120, 12)] * 12
        panels = [_commands(p, metrics)[1] for p in case["expected"]]
        self.assertEqual(len(panels), 6)
        self.assertEqual([group[-1][1] for group in panels], [42, 2, 2, 42, 42, 2])
        self.assertEqual(panels[0][2][3], 120)
        self.assertEqual(panels[0][1][3], 30)

    def test_ellipsis_computes_but_does_not_replace_clipped_flex_text(self):
        case = self.cases["text-overflow-on-flexbox-001"]
        requests = protocol.requests(case)
        self.assertTrue(requests[-1].startswith("css computed "))
        for line in requests[:4]:
            self.assertIn("text-overflow:ellipsis", bytes.fromhex(line.split()[4]).decode())
        runs = case["boxes"][-1]["children"]
        self.assertTrue(runs[0]["text_anonymous"] and runs[1]["label_bold"] and runs[2]["text_anonymous"])
        self.assertTrue(case["boxes"][2]["children"][0]["text_label"])
        probe = "0 0 160 20"
        raw = [f"100 20 1 {word*20} {probe} 0 0 0 100 20 {weight}" for word, weight in zip("Abc", (400, 700, 400))]
        raw.append(f"100 20 3 {'D'*20} {probe} 0 0 0 100 20 400 ee 160 0 16 20 0 0 0 100 20 700 "
                   f"{'F'*20} 176 0 160 20 0 0 0 100 20 400")
        raw.extend([probe]*4 + ["0 0 16 20", probe, "ok:ellipsis"])
        self.assertEqual(flow_stack.compare_layout(case, raw)["status"], "passed")
        with self.assertRaises(ValueError):
            flow_stack.compare(case, raw)
        for before, after in (("AAAAAAAA", "A..."), ("100 20 700", "101 20 700"), ("700", "400"),
                              ("ee 160", "ee 150"), ("ok:ellipsis", "ok:clip")):
            wrong = [s.replace(before, after) for s in raw]
            self.assertEqual(flow_stack.compare_layout(case, wrong)["status"], "failed")

    def test_paint_order_cannot_pass_when_red_is_visible(self):
        case = self.cases["order-painting"]
        self.assertTrue(protocol.requests(case)[0].startswith("paint "))
        visible = "100 100 2 0 0 100 100 32768 0 0 0 50 100 16711680 0"
        self.assertEqual(evaluate.compare(case, [("ok", visible)])["differing_pixels"], 5000)


if __name__ == "__main__":
    unittest.main()
