"""Exercise the real WPT markup, including pseudo declarations and collapsed margins."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, flow_list, flow_stack, inventory, protocol, reference_labels


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Lists(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        rows = inventory.inventory(folder, names)

        def css(fixtures, browser):
            fixtures[0]["nodes"][0]["default_family"] = "Example"
            return [[{"padding-left": "16px"}]]

        with patch.object(reference_labels, "computed_styles", side_effect=css):
            browser = object()
            cls.cases = {name: flow_stack.collect(folder/name, rows[name], browser) for name in flow_list.TARGETS}

    def test_never_supply_control_placements_or_verdicts(self):
        for cases in self.cases.values():
            for c in cases:
                self.assertIn(c["kind"], ("stack", "css"))
                self.assertEqual(protocol.requests(c), protocol.requests(dict(c, expected=None, reference="", name="")))

    def test_display_rejection_is_not_a_failed_or_empty_css_query(self):
        strict, cascade, case = self.cases["flexbox_display.html"]
        self.assertTrue(protocol.requests(strict)[0].startswith("css invalid "))
        self.assertEqual(evaluate.compare(strict, [("error", "missing property")])["status"], "failed")
        self.assertEqual(evaluate.compare(cascade, [("ok", "ok:flex")])["status"], "failed")
        self.assertEqual(case["boxes"][0]["style"], "display:block;display:flex inline-flex")
        paint = ("784 138 5 #1 0 0 784 138 3368652 - 33 33 718 20 16763904 filler 33 33 40 20 0 "
                 "- 33 85 718 20 16763904 Antidisestablishmentarianism 33 85 260 20 0")
        probes = ["0 0 40 20", "0 0 260 20"]
        self.assertEqual(flow_stack.compare_layout(case, [paint, *probes])["status"], "passed")
        with self.assertRaises(ValueError):
            flow_stack.compare(case, [paint, *probes])
        for token, replacement in (("33 85", "33 117"), ("#1", "-"), ("718", "719"), ("filler", "fill")):
            wrong = paint.replace(token, replacement)
            self.assertEqual(flow_stack.compare_layout(case, [wrong, *probes])["status"], "failed")

    def test_first_line_cannot_justify_the_first_row(self):
        value, pseudo, case = self.cases["flexbox_first-line.html"]
        self.assertTrue(protocol.requests(pseudo)[0].startswith("css first_line "))
        self.assertIn(b"justify-content:space-around".hex(), protocol.requests(pseudo)[0])
        self.assertEqual(evaluate.compare(value, [("ok", "ok:space-around")])["status"], "passed")
        self.assertEqual(evaluate.compare(pseudo, [("ok", "ok:space-around")])["status"], "failed")
        self.assertEqual(evaluate.compare(pseudo, [("ok", "ok:normal")])["status"], "passed")
        probes = [f"0 0 {w} 20" for w in (40, 260, 40, 260, 260, 40, 260, 40)]
        size, commands = flow_list._commands(case["expected"], probes)
        self.assertEqual(size, [900, 172])
        self.assertEqual(commands[1][1:5], [32, 32, 42, 22])
        self.assertEqual(commands[9][1:5], [32, 118, 262, 22])
        raw = "900 172 17 " + " ".join(str(v) for layer in commands for v in layer)
        self.assertEqual(flow_stack.compare_layout(case, [raw, *probes])["status"], "passed")
        with self.assertRaises(ValueError):
            flow_stack.compare(case, [raw, *probes])
        shifted = raw.replace("#1 32 32", "#1 35 32")
        self.assertEqual(flow_stack.compare_layout(case, [shifted, *probes])["status"], "failed")


if __name__ == "__main__":
    unittest.main()
