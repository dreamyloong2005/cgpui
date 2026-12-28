"""Guard placement host independence, opaque comparisons and reviewed scripts."""
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import cascade, inventory, lanes_placement as placement, protocol, reftest
from grid_wpt_support import lanes_placement_names, lanes_placement_stacks, lanes_placement_text
from grid_wpt_support.corpus import CACHE

GRID = CACHE / "upstream/css/css-grid"
GROUPS = ("grid-lanes/item-placement", "grid-lanes/grid-placement")


def node(parent):
    return dict(tag="div", line=1, text="", attrs={}, parent=parent)


class PlacementTest(unittest.TestCase):
    def test_native_stack_source_never_depends_on_reference_width(self):
        tree = [node(-1), node(0)]
        ref = [node(-1), node(0), node(1)]
        style = {"display": "grid-lanes", "grid-template-rows": "20px", "width": "35px"}
        leaf = {"width": "30px", "background-color": "rgb(255, 0, 0)"}

        def run(width):
            return placement.pair(tree, [style, leaf], ref,
                                  [dict(style, display="grid"), {"display": "flex"}, dict(leaf, width=width)],
                                  "ref", [{}, {}])
        a, b = run("30px"), run("31px")
        self.assertEqual(protocol.request(0, a), protocol.request(0, b))
        self.assertNotEqual(protocol.request(0, a["reference_case"]), protocol.request(0, b["reference_case"]))
        with self.assertRaisesRegex(ValueError, "shrinking"):
            run("36px")
        with self.assertRaisesRegex(ValueError, "translation"):
            lanes_placement_stacks.lower(tree, [dict(style, display="grid"), dict(leaf, transform="scale(2)")], 0)

    def test_named_labels_require_same_box_count_and_no_overlap(self):
        boxes = [[0, 0, 800, 400]] + [[0, 15*i, 40, 15] for i in range(20)] + [[0, 0, 1, 1]]*19
        reverse = list(range(20, 0, -1))
        matched = lanes_placement_names.match_labels(boxes, reverse)
        self.assertEqual(matched[1], boxes[20])
        self.assertEqual(matched[21:], boxes[21:])
        for bad in (boxes[:-1], boxes+[boxes[0]], boxes[:2]+[boxes[1]]+boxes[3:]):
            with self.assertRaises(ValueError):
                lanes_placement_names.match_labels(bad, reverse)

    def test_script_hashes_and_source_less_image_contract(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            for name in lanes_placement_text.HASHES:
                path = base/name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text("<script>bad()</script>", encoding="utf-8")
                with self.assertRaisesRegex(ValueError, "unreviewed"):
                    reftest.fixture_input(name, base, True)
            for extra in (' src="img.png"', ' onload="attack()"', " alt='unknown'"):
                name = placement.NO_SOURCE
                (base/name).write_text(f'<grid><img width="20" height="20"{extra}></grid>', encoding="utf-8")
                with self.assertRaises(ValueError):
                    reftest.fixture_input(name, base, True)

    @unittest.skipUnless((GRID/placement.NO_SOURCE).is_file() and cascade.browser_path(), "requires WPT and Chromium")
    def test_pinned_placement_corpus_builds_native_pairs(self):
        paths = sorted(p.relative_to(GRID).as_posix() for group in GROUPS for p in (GRID/group).rglob("*.html"))
        files = inventory.inventory(GRID, paths)
        names = [n for n in paths if files[n]["type"] == "reftest" and placement.matches(n)]
        checks = reftest.collect(GRID, files, names, cascade.browser_path())
        self.assertEqual(len(names), 40)
        self.assertEqual(sum(map(len, checks.values())), 64)
        for name, rows in checks.items():
            for row in rows:
                self.assertEqual(row["kind"], "reftest", name)
                self.assertEqual(row["context"]["grid_profile"], 1)
                self.assertNotEqual(protocol.request(0, row), protocol.request(0, row["reference_case"]))
                self.assertEqual(reftest.compare(row, "", [])["status"], "failed")
        image = checks[placement.NO_SOURCE][0]["children"][0]
        self.assertEqual(image["width_percent"], 100)
        self.assertTrue(image["missing_image"])
        self.assertIn("aspect-ratio:auto 400 / 400", image["declarations"])
        self.assertEqual(checks[lanes_placement_text.RESIZE][0]["to"], "1%")
        self.assertEqual(sum(r["reference_case"].get("property") == "follow-first-item"
                             for rows in checks.values() for r in rows), 2)
        ratios = [r["to"] for rows in checks.values() for r in rows if r.get("property") == "lane-tolerance-ratio"]
        self.assertEqual(ratios, ["aspect-ratio:2 / 1", "aspect-ratio:1 / 2"])


if __name__ == "__main__":
    unittest.main()
