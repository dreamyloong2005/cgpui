"""Scrolling Grid items must preserve both gutters and percentage descendants."""
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import cascade, corpus, inventory, item_scroll_panels as item_scroll, protocol, reftest

GRID = corpus.CACHE / "upstream" / corpus.GRID


class ItemScroll(unittest.TestCase):
    def test_paint_alone_does_not_vouch_for_the_scrollport(self):
        client = [2, 3, 54, 32, 1, 1, 7, 8, 40, 20]
        row = dict(kind="reftest", property="item-scroll", expected_client=client,
                   expected_frame=[99, 62], expected_rectangles=[[7, 8, 40, 20, 0, 128, 0]])
        data = " ".join(map(str, client))+" | 99 62 0 : 7 8 40 20 0 128 0"
        self.assertEqual(reftest.compare(row, data)["status"], "passed")
        for changed in ("", data.split(" | ")[1], data.replace("1 1", "1 0"), data.replace("54", "55"),
                        data.replace("40", "41", 1), data.replace("32", "nan"), data.replace("128", "127"),
                        data.replace("99", "98"), data+" 0 0 1 1 0 0 0"):
            with self.subTest(changed=changed):
                self.assertEqual(reftest.compare(row, changed)["status"], "failed")

    @unittest.skipUnless((GRID/item_scroll.PLAIN).exists() and cascade.browser_path(), "requires WPT and CSS cascade")
    def test_replaced_and_ordinary_percentage_items(self):
        names = sorted(item_scroll.NAMES)
        refs = [n.replace(".html", "-ref.html") for n in names]
        rows = reftest.collect(GRID, inventory.inventory(GRID, names+refs), names, cascade.browser_path())
        for name in names:
            with self.subTest(name=name):
                self.assertEqual(len(rows[name]), 9)
                self.assertEqual([r["panel_index"] for r in rows[name]], list(range(9)))
                for i, row in enumerate(rows[name]):
                    item, leaf = row["children"]
                    self.assertEqual(item["declarations"], "writing-mode:"+("horizontal-tb", "vertical-lr",
                                                                            "vertical-rl")[i//3])
                    self.assertEqual((item["bar_width"], item["bar_height"]), (17, 13))
                    self.assertEqual((leaf["width_percent"], leaf["height_percent"]), (100, 100))
                    self.assertEqual("image_width" in leaf, name == item_scroll.IMAGE)
                    self.assertEqual(row["expected_frame"], [180, 130])
                    self.assertEqual(row["expected_client"], [22, 28, 115, 65, 1, 1, 42, 33, 80, 50])
                    self.assertEqual(protocol.request(0, row),
                                     protocol.request(0, dict(row, expected_client=[], expected_rectangles=[])))
                # Preserve the actual final image class; unlike the plain
                # block fixture, the last two modes include a repeat.
                last = rows[name][-1]["children"][1]
                self.assertEqual(last["declarations"], "writing-mode:vertical-" +
                                 ("rl" if name == item_scroll.IMAGE else "lr"))


if __name__ == "__main__":
    unittest.main()
