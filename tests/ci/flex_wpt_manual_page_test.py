"""Check page boundary provenance and preservation of every painted continuation."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, manual_page_case, manual_page_pixels, manual_pages


class Rendering(unittest.TestCase):
    def test_clips_use_pixel_centres_like_the_continuous_compositor(self):
        case = dict(sheet=[2, 3], media="print", box={}, trailing="")
        response = "0 0 2 4 | 0 4 4 0 0 2 0 1.5 1 1.5 2.5 0 | 1 R 0 1.5 2 2.5 255 0 0"
        result = manual_page_pixels.decode(case, response)
        self.assertEqual([p["red_pixels"] for p in result["pages"]], [0, 6])

    def test_screen_has_no_page_breaks(self):
        case = dict(sheet=[2, 2], media="screen", box={}, trailing="")
        response = "0 0 2 4 | 0 4 4 0 0 2 0 2 0 2 2 0 | 1 R 0 2 2 2 255 0 0"
        with self.assertRaises(ValueError):
            manual_page_pixels.decode(case, response)
        result = manual_page_pixels.decode(case, response.replace("2 0 2 0 2 2 0", "1 0 4 0"))
        self.assertEqual([p["height"] for p in result["pages"]], [4])

    def test_contiguous_native_cuts_and_all_page_images_are_required(self):
        case = dict(sheet=[2, 2], media="print", box={}, trailing="")
        response = "0 0 2 4 | 0 4 4 0 0 2 0 2 1 2 2 0 | 2 R 0 0 2 2 0 0 0 R 0 2 2 2 255 0 0"
        result = manual_page_pixels.decode(case, response)
        self.assertEqual([p["red_pixels"] for p in result["pages"]], [0, 4])
        self.assertTrue(result["fragments"]["cuts"][0]["forced"])
        for broken in ["0 2 1 3 1 0", "0 2 1", "0 2 1 2 1 0", "0 2 1 1 3 0"]:
            with self.assertRaises(ValueError):
                manual_page_pixels.decode(case, response.replace("0 2 1 2 2 0", broken))


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned Flexbox checkout")
class Paged(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cases = manual_pages.inputs(folder, inventory.inventory(folder, names), "Example", 16)
        cls.cases = {c["file"].split("break-")[-1]: c for c in cases}

    def test_no_verdict_or_external_cut_is_injected(self):
        self.assertEqual(len(self.cases), 13)
        for case in self.cases.values():
            self.assertIsNone(case["review"]["human_verdict"])
            self.assertEqual(case["status"], "unsupported")
            screen, paged = case["versions"]
            self.assertTrue(all(m[2] == "-" for m in screen["meta"]))
            self.assertTrue(any(m[2] != "-" for m in paged["meta"]))
            changed = deepcopy(paged)
            changed.update(expected="x", cuts=[0, 1])
            self.assertEqual(manual_page_case.request(changed), manual_page_case.request(paged))
            self.assertNotEqual(manual_page_case.request(screen), manual_page_case.request(paged))

    def test_reordered_row_keeps_the_break_on_the_original_item(self):
        _, v = self.cases["after-line-order.html"]["versions"]
        _, first, second = v["meta"]
        self.assertEqual(bytes.fromhex(first[2]), b"break-after:always")
        self.assertEqual(second[2], "-")
        self.assertIn("order:-1", v["box"]["children"][1]["style"])

    def test_natural_break_preserves_both_overflowing_percentages(self):
        screen, paged = self.cases["natural.html"]["versions"]
        for version in (screen, paged):
            self.assertEqual(version["box"]["height_percent"], 100)
            self.assertEqual([c["height_percent"] for c in version["box"]["children"]], [75, 75])
        self.assertEqual(paged["box"]["children"][1]["border_top"], 16)
        self.assertEqual(bytes.fromhex(paged["meta"][2][3]), b"FAIL")
        self.assertNotIn("border_top", screen["box"]["children"][1])


if __name__ == "__main__":
    unittest.main()
