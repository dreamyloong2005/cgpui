"""A visual observation is not permission to mark the WPT as passing."""
from collections import Counter
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference_labels, reference_manual, report


class Prompts(unittest.TestCase):
    def test_review_instructions_reject_active_markup_and_missing_text(self):
        for text in ("", "<script>run()</script>"):
            with self.assertRaises(ValueError):
                reference_manual.review("test.html", "visual", f"<title>x</title><p>{text}</p>".encode())


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Observations(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)
        cls.files = {n: r for n, r in rows.items() if r["type"] in ("manual", "visual")}

        def css(fixtures, _browser):
            fixtures[0]["nodes"][0]["default_family"] = "Example"
            return [[{"padding-left": "16px"}]]

        with patch.object(reference_labels, "computed_styles", side_effect=css):
            cls.cases = {c["file"]: c for c in evaluate.collect(folder, cls.files, object())}

    def test_all_37_pending_with_upstream_instructions_and_no_automatic_verdict(self):
        self.assertEqual(Counter(c["kind"] for c in self.cases.values()), {"visual": 16, "unsupported": 21})
        self.assertEqual(Counter(r["review"]["mode"] for r in self.files.values()),
                         {"visual": 16, "paged": 13, "hover-transition": 7, "continuous-animation": 1})
        for name, case in self.cases.items():
            self.assertIsNone(case["review"]["human_verdict"])
            self.assertTrue(case["review"]["instructions"])
            if case["kind"] == "visual":
                changed = deepcopy(case)
                changed["review"] = changed["panels"] = None
                self.assertEqual(protocol.requests(case), protocol.requests(changed), name)
            else:
                self.assertEqual(case["status"], "unsupported")
                self.assertNotIn("boxes", case)
        prefix = "interactive/flexbox_interactive_"
        self.assertIn("first page", self.files[prefix + "break-natural.html"]["review"]["instructions"])
        prompt = self.files[prefix + "flex-shrink-transitions-invalid.html"]["review"]["instructions"]
        self.assertIn("instantaneously", prompt)
        self.assertNotIn("<em>", prompt)

    def test_order_observations_are_in_physical_order_and_remain_unaccepted(self):
        case = deepcopy(self.cases["order-001.htm"])
        case.update(evaluate.compare(case, [("ok", "0 0 300 100 150 0 150 100 0 0 150 100")]))
        self.assertEqual(case["status"], "unsupported")
        observation, = case["observations"]
        self.assertEqual([m["background"] for m in observation["physical_order"]], ["blue", "orange"])
        self.assertEqual(observation["edge_and_item_gaps"], [0, 0, 0])
        rows = {case["file"]: deepcopy(self.files[case["file"]])}
        summary = report.summarize(rows, rows, [case], "*", "all", False)
        self.assertFalse(summary["selected_passed"])
        self.assertFalse(summary["full_inventory_accepted"])

    def test_reversed_column_and_equal_spacing_are_direct_observations(self):
        case = self.cases["flex-direction-column-reverse-001-visual.html"]
        self.assertIn("flex-direction:column-reverse", case["boxes"][0]["style"])
        self.assertEqual(case["boxes"][0]["children"][0]["height"], 50)
        row = "0 0 200 200 0 150 50 50 0 100 50 50 0 50 50 50"
        observation, = evaluate.compare(case, [("ok", row)])["observations"]
        self.assertEqual(observation["axis"], "y")
        self.assertEqual([m["label"] for m in observation["physical_order"]], ["3", "2", "1"])
        self.assertEqual(observation["edge_and_item_gaps"], [50, 0, 0, 0])
        case = self.cases["justify-content_center.html"]
        row = "0 0 200 200 55 0 30 200 85 0 30 200 115 0 30 200"
        observation, = evaluate.compare(case, [("ok", row)])["observations"]
        self.assertEqual(observation["edge_and_item_gaps"], [55, 0, 0, 55])

    def test_native_label_baselines_do_not_claim_underline_rasterization(self):
        case = self.cases["align-self-010.html"]
        self.assertTrue(all(b["measure_baseline"] for b in case["boxes"][1:]))
        row = "0 0 784 102 1 11 30 90 31 21 30 50 61 1 30 100 91 16 30 80"
        probes = [("ok", f"0 {n} 28 33") for n in (20, 10, 30, 15)]
        result = evaluate.compare(case, [("ok", row), *probes])
        items = result["observations"][0]["physical_order"]
        self.assertEqual([i["baseline_y"] for i in items], [31, 31, 31, 31])
        self.assertEqual(result["status"], "unsupported")
        self.assertEqual(evaluate.compare(case, [("error", "missing probe")])["status"], "failed")


if __name__ == "__main__":
    unittest.main()
