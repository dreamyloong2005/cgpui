"""Non-shared controls: labelled rows, positioned images and multi-phase changes."""
from collections import Counter
from copy import deepcopy
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, flows, inventory, protocol
from flex_wpt_support.flows_changes import phases
from flex_wpt_support.flows_source import Panel


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Flows(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.folder = folder
        cls.cases = {}
        with patch.object(flows, "defaults", return_value=("Times New Roman", 16)):
            for name, row in inventory.inventory(folder, names).items():
                path = folder / name
                checks = flows.collect(path, row)
                if checks and checks[0].get("comparison", "").startswith(("form-", "figure-", "ratio-block")):
                    continue  # Separate suites cover forms, figures and all 14 ratio block controls.
                if checks:
                    case, = checks
                    if not name.startswith("flex-") or "/css/reference/" in row["references"][0][0]:
                        raise AssertionError("outside local control scope: " + name)
                    cls.cases[path.stem] = case

    def test_supported_controls_and_disjoint_native_inputs(self):
        counts = Counter(c.get("comparison", c["kind"]) for c in self.cases.values())
        self.assertEqual(counts, {"labelled-flow-border-boxes": 18, "caption-relative-solid-rgb": 21,
                                  "nested-label-baselines": 3, "intrinsic-cell-border-boxes": 2,
                                  "stretched-column-basis": 1, "replaced-icon-viewports": 2,
                                  "inline-native-runs": 3})
        for case in self.cases.values():
            if case["kind"] == "unsupported":
                self.assertTrue(case["reason"])
                self.assertNotIn("boxes", case)
                continue
            changed = deepcopy(case)
            changed["expected"] = None
            self.assertEqual(protocol.requests(changed), protocol.requests(case))
            self.assertEqual(flows.compare(case, [])["status"], "failed")

    def test_align_content_center_overflows_by_one_margin(self):
        case = self.cases["flex-align-content-center"]
        box, = case["boxes"]
        self.assertIn("align-content:center", box["style"])
        self.assertTrue(all(c["margin_top"] == 16 and c["margin_bottom"] == 16 for c in box["children"]))
        frames = [[0, 0, 322, 98], [17, 1, 128, 32], [177, 1, 128, 32], [17, 65, 128, 32], [177, 65, 128, 32]]
        self.assertEqual(flows.compare(case, [frames])["status"], "passed")
        frames[1][1] += 16
        self.assertEqual(flows.compare(case, [frames])["max_difference"], 16)

    def test_reversed_column_follows_label_order_and_block_margin_collapse(self):
        case = self.cases["flex-direction-column-reverse"]
        box, *probes = case["boxes"]
        self.assertIn("column-reverse", box["style"])
        self.assertEqual(len(probes), 4)
        self.assertTrue(all(n["measure_text"] and not n.keys() & {"width", "height", "style"} for n in probes))
        frames = [[0, 0, 784, 202], *[[17, top, 128, 18] for top in (167, 117, 67, 17)]]
        readings = [[[0, 0, 35, 18]]] * 4
        self.assertEqual(flows.compare(case, [frames, *readings])["status"], "passed")
        frames[1:] = reversed(frames[1:])
        self.assertEqual(flows.compare(case, [frames, *readings])["max_difference"], 150)
        self.assertEqual(flows.compare(case, [frames])["status"], "failed")

    def test_reverse_wrap_corresponds_to_cleared_reference_floats(self):
        case = self.cases["multi-line-wrap-reverse-row-reverse"]
        frames = [[0, 0, 300, 78], [0, 62, 290, 16], [150, 36, 140, 16], [0, 36, 140, 16],
                  [200, 10, 90, 16], [100, 10, 90, 16], [0, 10, 90, 16]]
        readings = [[[0, 0, 24, 16]]] * 6
        self.assertEqual(flows.compare(case, [frames, *readings])["status"], "passed")
        frames[2][1] += 1
        self.assertEqual(flows.compare(case, [frames, *readings])["max_difference"], 1)
        ahem = self.cases["multi-line-wrap-reverse-column-reverse"]["boxes"][0]
        self.assertEqual(ahem["available_width"], 800)
        self.assertEqual(ahem["children"][0]["word_0"], 48)

    def test_all_class_writes_and_appends_are_retained(self):
        case = self.cases["flex-direction-modify"]
        states = [case["before"], *case["during"], case["boxes"]]
        self.assertEqual([b["style"] for b, in states], ["", "flex-direction:row",
                         "flex-direction:row-reverse", "flex-direction:column", "", "flex-direction:row"])
        line, *probes = protocol.requests(case)
        self.assertTrue(line.startswith("panel label_flow 5 "))
        self.assertEqual(len(probes), 3)
        case = self.cases["flex-direction-with-element-insert"]
        self.assertEqual(len(case["boxes"]), 4)
        for old, new in zip(case["before"], case["boxes"], strict=True):
            self.assertEqual(old["children"], new["children"][:-1])
            self.assertEqual(new["children"][-1]["text_char_0"], ord("n"))
        doc = Panel(self.folder / case["name"], "/css/css-flexbox/" + case["name"])
        doc.scripts[0] += "unexpected();"
        with self.assertRaises(ValueError):
            phases(doc)

    def test_absolute_image_uses_authored_insets_and_real_one_pixel_asset(self):
        case = self.cases["flex-abspos-inset-nested-001"]
        outer, = case["boxes"]
        intermediate = outer["children"][0]["children"][0]
        self.assertEqual(intermediate["height_percent"], 100)
        inner, = intermediate["children"]
        self.assertTrue(inner["absolute"])
        self.assertEqual((inner["top"], inner["bottom"]), (0, 0))
        self.assertNotIn("height", inner)
        image, = inner["children"]
        self.assertEqual((image["image_width"], image["image_height"]), (1, 1))
        frames = [[0, 0, 784, 200]] * 3 + [[0, 0, 200, 200], [0, 0, 200, 200]]
        self.assertEqual(flows.compare(case, [frames])["status"], "passed")
        frames[-1][2:] = [1, 1]
        self.assertEqual(flows.compare(case, [frames])["differing_pixels"], 39999)

    def test_resize_retains_image_and_both_percentages(self):
        case = self.cases["flex-aspect-ratio-resize-001"]
        old, = case["before"]
        new, = case["boxes"]
        self.assertEqual((old["width"], new["width"]), (500, 200))
        self.assertEqual(old["children"], new["children"])
        img = new["children"][0]["children"][0]
        self.assertEqual((img["width_percent"], img["height_percent"]), (100, 100))
        self.assertTrue(protocol.requests(case)[0].startswith("paint observed relayout 1 "))

    def test_transparent_padding_and_negative_backdrops_are_compared(self):
        case = self.cases["flex-aspect-ratio-intrinsic-padding-001"]
        frames = [[0, 0, 240, 140], [0, 0, 240, 140]]
        self.assertEqual(flows.compare(case, [frames])["actual"], [[20, 20, 200, 100, 0x008000]])
        case = self.cases["flex-aspect-ratio-img-row-014"]
        image, = case["boxes"][0]["children"]
        self.assertEqual((image["image_width"], image["image_height"], image["width_percent"]), (20, 50, 30))
        frames = [[0, 0, 302, 227], [1, 1, 90, 225]]
        self.assertEqual(flows.compare(case, [frames])["status"], "passed")
        frames[1][2] = 89
        self.assertEqual(flows.compare(case, [frames])["differing_pixels"], 225)

    def test_nested_frames_are_root_relative_not_parent_relative(self):
        case = self.cases["flex-item-position-relative-001"]
        frames = [[0, 0, 100, 100], [50, 50, 50, 50], [100, 100, 50, 50]]
        self.assertEqual(flows.compare(case, [frames])["status"], "passed")
        frames[-1][:2] = [50, 50]
        self.assertEqual(flows.compare(case, [frames])["differing_pixels"], 2500)

    def test_nested_last_and_reversed_first_baseline(self):
        for name, y, a, b, ref, height in [
                ("flex-order-last-baseline", 61, 61, 71, 82, 102),
                ("flex-order-wrap-reverse-baseline", 1, 31, 1, 12, 152)]:
            case = self.cases[name]
            box, *probes = case["boxes"]
            self.assertTrue(all(p["measure_baseline"] and p["measure_text"] for p in probes))
            self.assertIn("order:1", box["children"][0]["children"][0]["style"])
            self.assertNotIn("order", str(case["expected"]))
            runs = [[[0, 8, 8, 10]], [[0, 24, 22, 30]], [[0, 13, 25, 16]]]
            frames = [[0, 0, 784, height], [1, y, 60, 40], [1, a, 60, 10],
                      [1, b, 60, 30], [61, ref, 25, 16]]
            self.assertEqual(flows.compare(case, [frames, *runs])["status"], "passed")
            frames[-1][1] += 1
            self.assertEqual(flows.compare(case, [frames, *runs])["max_difference"], 1)

    def test_hard_breaks_and_intrinsic_minima_are_not_expected_sizes(self):
        case = self.cases["flex-item-min-height-min-content-overflow"]
        child, = case["boxes"][0]["children"]
        self.assertTrue(child["min_height_min_content"] and child["scrollable_y"])
        self.assertEqual([child[f"word_{i}"] for i in range(7)], [20, -2, 20, -2, 20, -2, 20])
        frames = [[0, 0, 20, 40], [0, 0, 20, 80]]
        self.assertEqual(flows.compare(case, [frames])["status"], "passed")
        frames[-1][-1] = 40
        self.assertEqual(flows.compare(case, [frames])["status"], "failed")
        case = self.cases["flex-item-min-block-size-intrinsic-max-block-size"]
        for box, keyword in zip(case["boxes"], ("min_content", "max_content", "fit_content"), strict=True):
            child, = box["children"]
            self.assertTrue(child["min_height_" + keyword])
            self.assertEqual(child["max_height"], 10)


if __name__ == "__main__":
    unittest.main()
