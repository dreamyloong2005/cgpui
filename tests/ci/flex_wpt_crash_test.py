"""Crash programs must preserve the authored failure trigger, not just end state."""
from collections import Counter
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import balance, corpus, crash, css_cases, inventory, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Crash(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.cases = {}
        for name, row in inventory.inventory(folder, names).items():
            if row["type"] != "crashtest":
                continue
            path = folder / name
            if css_cases.handles(path):
                case, = css_cases.collect(path)
            elif path.parent.name == "balance":
                case, = balance.collect(path, row)
            else:
                case, = crash.collect(path, row)
            cls.cases[name] = case

    def test_all_urls_preserve_their_host_or_have_a_reason(self):
        self.assertEqual(len(self.cases), 29)
        self.assertEqual(Counter(c["kind"] for c in self.cases.values()),
                         {"balance": 1, "css": 1, "crash": 27})
        for case in self.cases.values():
            if case["kind"] == "unsupported":
                self.assertTrue(case["reason"])
                self.assertNotIn("requests", case)
            if case["kind"] == "crash":
                lines = protocol.requests(case)
                self.assertTrue(all(line.startswith("crash ") for line in lines))
                changed = deepcopy(case)
                changed["expected"] = ["altered"]
                self.assertEqual(protocol.requests(changed), lines)

    def test_anonymous_document_whitespace_reaches_the_native_text_generator(self):
        case = self.cases["anonymous-flex-item-document-white-space-crash.html"]
        self.assertEqual([line.split()[-1] for line in case["requests"]], ["0a0d", "0d", "0c"])
        self.assertEqual(crash.compare(case, ["1 1 1 0"] * 3)["status"], "passed")
        self.assertEqual(crash.compare(case, ["1 1 1 0"] * 2)["status"], "failed")

    def test_removal_must_destroy_the_original_item_and_relayout_its_parent(self):
        case = self.cases["remove-out-of-flow-child-crash.html"]
        request, = case["requests"]
        self.assertIn("absolute 1", request)
        self.assertEqual(request.count(b"display: inline-flex;".hex()), 2)
        self.assertEqual(crash.compare(case, ["3 3 1 0"])["status"], "failed")
        self.assertEqual(crash.compare(case, ["3 3 2 1"])["status"], "passed")
        merge = self.cases["crashtests/anonymous-block-merge.html"]
        self.assertIn(" 0 " + b"text".hex() + " ", merge["requests"][0])
        self.assertEqual(merge["expected"], ["2 1 2 1"])

    def test_fractional_and_absurd_values_are_not_simplified(self):
        shrink = self.cases["flex-shrink-large-value-crash.html"]["requests"][0]
        self.assertIn(b"flex-shrink: 130000000000000;".hex(), shrink)
        self.assertIn("min_width 50.5", shrink)
        rounding = self.cases["negative-flex-rounding-crash.html"]["requests"][0]
        for term in ("padding_bottom 5.6", "margin_top 3.2", "margin_bottom 3.2",
                     "line_height 9.0", "line_height 12.0"):
            self.assertIn(term, rounding)
        absurd = self.cases["inline-flexbox-absurd-block-size-crash.html"]["requests"][0]
        self.assertIn("padding_percent_bottom 3959291058", absurd)
        self.assertEqual(absurd.count(b"visibility: collapse;".hex()), 3)

    def test_intrinsic_inputs_are_not_replaced_with_computed_sizes(self):
        col = self.cases["intrinsic-size/col-wrap-crash.html"]["requests"][0]
        for term in ("width_min_content 1", "vertical_rl 1", "text_char_0 99"):
            self.assertIn(term, col)
        self.assertIn("min_height_min_content 1", self.cases["min-height-min-content-crash.html"]["requests"][0])
        self.assertIn("margin_left -64", self.cases["negative-flex-margins-crash.html"]["requests"][0])

    def test_transforms_and_the_implicit_item_survive_mutation(self):
        rotated = self.cases["contain-size-layout-abspos-flex-container-crash.html"]
        request, = rotated["requests"]
        self.assertIn("block_host 1 @rotate 14", request)
        self.assertIn("absolute 1 flex 1", request)
        text = request.split("@contain-size-layout 0 +")[1].split()[0]
        self.assertEqual(bytes.fromhex(text).strip(), b"x")
        self.assertEqual(crash.compare(rotated, ["3 1 2 1"])["status"], "passed")
        self.assertEqual(crash.compare(rotated, ["3 1 1 0"])["status"], "failed")
        mixed = self.cases["mixed-containing-blocks-crash.html"]
        request, = mixed["requests"]
        self.assertRegex(request, r"@translate-x 1 .*positioned 1 .*absolute 1 ")
        self.assertEqual(crash.compare(mixed, ["4 3 1 0"])["status"], "passed")


if __name__ == "__main__":
    unittest.main()
