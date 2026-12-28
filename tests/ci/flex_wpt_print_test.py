"""Regressions for multipage reference and input isolation."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from flex_wpt_support import corpus, inventory, printing, protocol


@unittest.skipUnless((corpus.CACHE / "upstream").is_dir(), "requires pinned checkout")
class PrintTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder, names = corpus.checkout(corpus.CACHE / "upstream")
        cls.rows = inventory.inventory(cls.folder, names)

    def test_print_transport_and_receipt_must_include_colour(self):
        name = "break-nested-float-in-flex-item-001-print.html"
        case, = printing.collect(self.folder / name, self.rows[name])
        recoloured = dict(case, ink=0xff0000)
        self.assertNotEqual(protocol.requests(recoloured), protocol.requests(case))
        with self.assertRaises(ValueError):
            printing.compare(case, "0 0 192 192 " * 3)

    def test_print_rejects_unclipped_image_bounds(self):
        name = "inline-flexbox-vertical-rl-image-flexitem-crash-print.html"
        case, = printing.collect(self.folder / name, self.rows[name])
        with self.assertRaises(ValueError):
            printing.compare(case, "16 16 0 40 16 16 16")

    def test_print_mismatch_requires_visible_image_pixels(self):
        name = "inline-flexbox-vertical-rl-image-flexitem-crash-print.html"
        case, = printing.collect(self.folder / name, self.rows[name])
        self.assertEqual(case["kind"], "print", case)
        query, = protocol.requests(case)
        self.assertTrue(query.startswith("print image "))
        self.assertNotIn(case["rgba"], query)
        draw = "16 16 752 40 16 16 752 0 16 960"
        sample = printing.compare(case, draw)
        self.assertEqual(sample["status"], "passed")
        self.assertEqual(sample["actual"][0]["nonwhite_pixels"], 153)
        for bad in ("16 16 752 40 0 16 752 0 16 960", "16 16 736 40 16 16 752 0 16 960",
                    "16 16 752 960 16 16 752 0 16 960", "16 16 752 40 16 16 752 0 16 40"):
            self.assertEqual(printing.compare(case, bad)["status"], "failed")
        for invalid in ("16 16", "15 16 752 40 16 16 752 0 16 960", "16 16 nan 40 16 16 752 0 16 960",
                        "16 16 752 40 16 16 752 0 17 960"):
            with self.assertRaises(ValueError):
                printing.compare(case, invalid)
        from hashlib import sha256
        for blank in (bytes(1024), bytes([255])*1024):
            control = dict(case, rgba=blank.hex(), source_sha256=sha256(blank).hexdigest())
            self.assertEqual(printing.compare(control, draw)["status"], "failed")

    def test_all_pages_including_clearance(self):
        for n in (1, 2):
            name = f"break-nested-float-in-flex-item-{n:03}-print.html"
            case, = printing.collect(self.folder / name, self.rows[name])
            self.assertEqual(case["kind"], "print", case)
            self.assertEqual(len(case["expected"]), 3)
            pages = [f"48 {y} 192 576 48 48 384 192 32768 " for y in (48, -144, -336)]
            draws = "".join(pages)
            self.assertEqual(printing.compare(case, draws)["status"], "passed")
            for bad in (pages[0], draws + pages[0], draws.replace("32768", "16711680", 1),
                        draws.replace("-336", "-337"), draws.replace("384 192", "384 191", 1),
                        draws.replace("48 -144", "49 -144")):
                self.assertEqual(printing.compare(case, bad)["status"], "failed")
            modified = deepcopy(case)
            modified["expected"][2][0][2] -= 1
            self.assertEqual(protocol.requests(modified), protocol.requests(case))
            self.assertEqual(printing.compare(modified, draws)["status"], "failed")
            for invalid in ("0 0 192", draws.replace("32768", "0.5", 1), draws.replace("384 192", "384 193", 1)):
                with self.assertRaises(ValueError):
                    printing.compare(case, invalid)
