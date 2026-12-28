"""Regression checks for the Opera panels, generated labels and blank references."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, evaluate, inventory, protocol, reference, reference_labels
from flex_wpt_support import reference_classic, reference_classic_blank


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class ClassicReferences(unittest.TestCase):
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
                if any(a.TARGET.fullmatch(name) for a in (reference_classic, reference_classic_blank)):
                    cls.cases[name.removeprefix("flexbox_").removesuffix(".html")], = reference.collect(
                        folder / name, row, browser)

    def test_reference_data_never_reaches_native_requests(self):
        self.assertEqual(len(self.cases), 36)
        for name, case in self.cases.items():
            altered = dict(deepcopy(case), expected=["bogus"], name="other", reference="other")
            self.assertEqual(protocol.requests(altered), protocol.requests(case), name)

    def test_adjacent_margins_and_duplicate_labels(self):
        probes = [[[0, 0, 40, 19]]] * 4
        for name, x, order in (("direction-column", 17, [17, 68, 119, 170]),
                               ("direction-column-reverse", 17, [170, 119, 68, 17]),
                               ("rtl-direction", 639, [170, 119, 68, 17])):
            case = self.cases[name]
            frames = [[0, 0, 784, 206]] + [[x, y, 128, 19] for y in order]
            self.assertEqual(reference.compare(case, [frames, *probes])["status"], "passed", name)
            frames[2][1] += 16
            self.assertEqual(reference.compare(case, [frames, *probes])["status"], "failed", name)

    def test_collapsed_box_consumes_no_space(self):
        case = self.cases["visibility-collapse"]
        probes = [[[0, 0, 40, 19]]] * 2
        frames = [[0, 0, 800, 85], [33, 33, 40, 19], [0, 0, 0, 0], [137, 33, 40, 19]]
        self.assertEqual(reference.compare(case, [frames, *probes])["status"], "passed")
        frames[2][2] = 1
        self.assertEqual(reference.compare(case, [frames, *probes])["status"], "failed")

    def test_pseudo_label_and_absolute_order(self):
        first, pseudo = self.cases["generated"]["boxes"][0]["children"]
        self.assertEqual(first["text_char_0"], ord("F"))
        self.assertEqual([pseudo[f"text_char_{i}"] for i in range(3)], [ord("y")] * 3)
        case = self.cases["order-abspos-space-around"]
        self.assertIn("order:-1", case["boxes"][0]["children"][1]["style"])
        frames = [[0, 0, 434, 130], [33, 1, 80, 128], [353, 1, 80, 0], [177, 1, 80, 128], [321, 1, 80, 128]]
        self.assertEqual(reference.compare(case, [frames] + [[[0, 0, 40, 19]]] * 3)["status"], "passed")

    def test_generated_container_is_in_a_block_with_auto_height(self):
        case = self.cases["generated-flex"]
        block, probe = case["boxes"]
        self.assertNotIn("height", block)
        self.assertNotIn("width", block)
        self.assertTrue(probe["measure_text"])
        frames = [[0, 0, 784, 66], [17, 17, 200, 32], [17, 17, 24, 32]]
        self.assertEqual(reference.compare(case, [frames, [[0, 0, 24, 19]]])["status"], "passed")
        frames[0][2] = 234
        self.assertEqual(reference.compare(case, [frames, [[0, 0, 24, 19]]])["status"], "failed")

    def test_order_reverses_groups_without_reversing_their_text(self):
        case = self.cases["order-box"]
        frames, = deepcopy(case["expected"])
        self.assertEqual([f[0] for f in frames], [0, 371, 388, 548, 17, 34, 194])
        frames[2], frames[3] = frames[3], frames[2]
        self.assertEqual(reference.compare(case, [frames])["status"], "failed")
        reverse, = self.cases["direction-row-reverse"]["expected"]
        self.assertEqual([f[0] for f in reverse], [0, 320, 160, 0])

    def test_zero_width_table_retains_five_unbroken_runs(self):
        case = self.cases["stf-table-singleline"]
        table, = case["boxes"]
        self.assertEqual(table["table_role"], 1)
        self.assertEqual(table["children"][0]["width"], 0)
        self.assertEqual([c["width"] for c in table["children"][0]["children"]], [200] * 5)
        self.assertEqual(case["expected"][0][2:], [[x, 16, 96, 16] for x in range(0, 480, 96)])

    def test_native_paint_must_cover_the_whole_red_host(self):
        case = self.cases["stf-table"]
        raw = "300 276 2 0 0 300 276 16711680 0 {} 0 300 276 16777215 0"
        for dx, status in ((0, "passed"), (1, "failed")):
            self.assertEqual(evaluate.compare(case, [("ok", raw.format(dx))])["status"], status)
        case = self.cases["order-noninteger-invalid"]
        for x, status in ((0, "passed"), (100, "failed")):
            raw = f"200 64 2 {x} 0 100 64 16711680 0 {100-x} 0 100 64 16777215 0"
            self.assertEqual(evaluate.compare(case, [("ok", raw)])["status"], status)

    def test_zero_width_host_does_not_prove_that_native_ink_is_clipped(self):
        case = self.cases["width-overflow"]
        for clip, status in (("1 0 0 0 64", "passed"), ("0", "failed")):
            raw = "0 64 6 0 0 0 64 16711680 0" + "".join(f" {x} 16 20 32 0 {clip}" for x in range(0, 100, 20))
            self.assertEqual(evaluate.compare(case, [("ok", raw)])["status"], status)


if __name__ == "__main__":
    unittest.main()
