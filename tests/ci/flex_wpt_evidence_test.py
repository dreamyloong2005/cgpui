"""A passing geometry comparison is not WPT reftest pixel evidence."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import report


class ReferenceEvidence(unittest.TestCase):
    def summarize(self, *records, category="reftest"):
        files = {"a.html": dict(type=category, urls=["/a.html"])}
        cases = [dict(dict(file="a.html", status="passed"), **record) for record in records]
        summary = report.summarize(files, files, cases, "*", "all", False)
        self.assertEqual(sum(summary["reference_evidence"].values()), 1)
        self.assertIn(files["a.html"]["reference_evidence"], summary["reference_evidence"])
        return summary

    def test_non_pixel_assertions_do_not_complete_the_gate(self):
        for case in (dict(kind="scroll"), dict(kind="gap", actual=[[0, 0, 5, 10]]),
                     dict(kind="paint", comparison="native-paint-list-rgb")):
            result = self.summarize(case)
            self.assertEqual(result["urls"], {"passed": 1})
            self.assertEqual(result["reference_evidence"], {"non-pixel": 1})
            self.assertFalse(result["full_inventory_accepted"])

    def test_rasterized_geometry_is_not_native_ink(self):
        case = dict(kind="square", actual=[], differing_pixels=0, comparison="caption-relative-solid-rgb")
        self.assertFalse(self.summarize(case)["full_inventory_accepted"])
        case.update(kind="paint", comparison="native-paint-list-rgb")
        result = self.summarize(case, dict(kind="scroll"))
        self.assertEqual(result["reference_evidence"], {"native-paint": 1})
        self.assertTrue(result["full_inventory_accepted"])
        case.update(status="failed", differing_pixels=1)
        self.assertFalse(self.summarize(case)["full_inventory_accepted"])

    def test_panels_need_both_digests_and_complete_coverage(self):
        panel = dict(actual_sha256="0"*64, control_sha256="0"*64, match=True)
        case = dict(kind="reftest", tile_controls=[{}], tile_ink=[panel])
        self.assertTrue(self.summarize(case)["full_inventory_accepted"])
        self.assertTrue(self.summarize(dict(kind="reftest", self_controls=[{}],
                                            self_ink=[panel]))["full_inventory_accepted"])
        case["tile_controls"].append({})
        self.assertFalse(self.summarize(case)["full_inventory_accepted"])
        case.update(tile_ink=[panel, dict(panel, control_sha256="1"*64)])
        self.assertFalse(self.summarize(case)["full_inventory_accepted"])

    def test_all_flow_and_diagram_trees_must_have_observations(self):
        for key, ink in (("paint_flows", "flows_ink"), ("diagram", "diagram_ink")):
            case = dict(kind="flows", boxes=[{}, {}], actual=[], differing_pixels=0)
            case[key] = True
            draw = dict(status="passed", actual=[], differing_pixels=0, draws=[[], []])
            case[ink] = draw
            self.assertTrue(self.summarize(case)["full_inventory_accepted"])
            for change in (dict(draws=[[]]), dict(draws=[None, None]), dict(status="failed"),
                           dict(differing_pixels=None), dict(actual=None)):
                case[ink] = dict(draw, **change)
                self.assertFalse(self.summarize(case)["full_inventory_accepted"])

    def test_invisible_image_is_observed_not_inferred_from_layout(self):
        case = dict(kind="paint", comparison="native-image-paint-list-rgb", actual=[], differing_pixels=0,
                    layout_ink=dict(status="passed", differing_pixels=0))
        image = dict(bounds=[1, 2, 3, 4], clip=[1, 2, 3, 4], source="blank-canvas", opacity=1, rgb=None)
        case["image_draw"] = image
        self.assertTrue(self.summarize(case)["full_inventory_accepted"])
        for key in ("bounds", "clip", "source", "opacity"):
            case["image_draw"] = {k: v for k, v in image.items() if k != key}
            self.assertFalse(self.summarize(case)["full_inventory_accepted"])
        case.update(image_draw=image, layout_ink=dict(status="failed", differing_pixels=12))
        self.assertFalse(self.summarize(case)["full_inventory_accepted"])

    def test_print_requires_all_pages(self):
        case = dict(kind="print", comparison="all-page-solid-rgb", pages=2, actual=[[], []],
                    expected=[[], []], draws=[dict(rgb=0, bounds=[0]*4, clip=[0]*4)])
        self.assertFalse(self.summarize(case, category="print-reftest")["full_inventory_accepted"])
        case["draws"] *= 2
        self.assertTrue(self.summarize(case, category="print-reftest")["full_inventory_accepted"])


if __name__ == "__main__":
    unittest.main()
