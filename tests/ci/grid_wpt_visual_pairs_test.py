"""Visual control discovery is explicit and independent of the test input."""
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import protocol, reftest, visual_pairs as vp


def node(parent=-1, text="", tag="div"):
    return dict(tag=tag, parent=parent, line=4, text=text)


def absolute(control):
    nodes = [node(text="same caption", tag="p"), node(), node(1), node(2), node(2 if control else 3)]
    fill = {"width": "100%", "height": "100%", "background-color": "rgb(0, 0, 255)"}
    leaf = fill | {"position": "absolute", "background-color": "rgb(0, 255, 0)"}
    if control:
        leaf.update(left="15px", top="5px")
    return dict(nodes=nodes, images=[]), [
        {"wrapper": [{}, {}]},
        {"position": "relative", "width": "120px", "height": "100px", "selected": True},
        {"display": "grid", "width": "80px", "height": "70px", "background-color": "rgb(8, 8, 8)",
         **{margin: "10px" for margin in vp.MARGINS}},
        fill | {"padding-left": "5px", "padding-top": "5px"}, leaf]


def baseline(control):
    root = {"wrapper": [{}, {"margin-top": "70px"}], "width": "150px", "align-items": "baseline",
            "display": "grid" if control else "grid-lanes", "background-color": "rgb(8, 8, 8)",
            "grid-template-rows": "auto auto"}
    if control:
        root["grid-template-columns"] = "min-content"
    run = {"font-size": "15px", "font-family": "Ahem", "line-height": "15px", "width": "40px",
           "grid-row-start": "1", "background-color": "rgb(255, 0, 0)"}
    spanning = run | {"grid-row-end": "3", "margin-top": "-20px", "padding-top": "25px"}
    return (dict(nodes=[node(), *(node(0, "É") for i in range(3))], images=[]),
            [root, spanning, run, run | {"grid-row-start": "2"}])


class VisualPairsTest(unittest.TestCase):
    def test_only_reviewed_sources_and_both_hashes(self):
        self.assertFalse(vp.matches("test-plan/index.html"))
        with tempfile.TemporaryDirectory() as folder:
            for name in (vp.ABSOLUTE, vp.BASELINE):
                self.assertTrue(vp.matches(name))
                ref = name.removesuffix(".html") + "-ref.html"
                self.assertFalse(vp.matches(ref))
                path = Path(folder) / name
                path.parent.mkdir(parents=True)
                path.write_bytes(b"test")
                (Path(folder) / ref).write_bytes(b"changed")
                pins = tuple(sha256(text).hexdigest() for text in (b"test", b"control"))
                with patch.dict(vp.PAIRS, {name: pins}), patch.object(vp, "fixture_input") as parser:
                    row, = vp.cases(Path(folder), name, object())
                    self.assertEqual(row["kind"], "unsupported")
                    self.assertEqual(row["visual_comparison"], "supplemental sibling reference")
                    self.assertIn("unreviewed", row["reason"])
                    parser.assert_not_called()

    def test_relative_basis_is_distinct_from_the_static_anchor(self):
        docs, css = zip(absolute(False), absolute(True))
        row = vp._pair(docs, css, "control", False)
        item, = row["children"]
        child, = item["children"]
        self.assertTrue(item["block_anchor"])
        self.assertEqual((child["cb_x"], child["cb_y"], child["cb_width"], child["cb_height"]),
                         (-10, 0, 120, 100))
        self.assertEqual((child["width_percent"], child["height_percent"]), (100, 100))
        self.assertFalse({"left", "top", "width", "height"} & child.keys())
        css[1][-1]["left"] = "16px"
        other = vp._pair(docs, css, "control", False)
        self.assertEqual(protocol.request(0, row), protocol.request(0, other))
        self.assertNotEqual(row["reference_case"], other["reference_case"])
        changed = reftest.compare(row, "15 5 120 100 0 255 0", [("ok", "16 5 120 100 0 255 0")])
        self.assertEqual(changed["status"], "failed")
        docs[1]["nodes"][0]["text"] = "different"
        with self.assertRaises(ValueError):
            vp._pair(docs, css, "control", False)

    def test_negative_margin_keeps_ink_above_grid_in_the_viewport(self):
        docs, css = zip(baseline(False), baseline(True))
        row = vp._pair(docs, css, "control", True)
        target = row["reference_case"]
        self.assertNotEqual(protocol.request(0, row), protocol.request(0, target))
        for tree in (row, target):
            self.assertEqual(tree["context"]["shift_y"], 70)
            first = tree["children"][0]
            self.assertEqual((first["margin_top"], first["padding_top"], first["ahem_accent"]), (-20, 25, 1))
            self.assertIn("grid-row-end:3", first["declarations"])
        self.assertTrue(row["context"]["lane_tree"])
        self.assertNotIn("lane_tree", target["context"])
        docs[0]["nodes"][1]["text"] = "A"
        with self.assertRaises(ValueError):
            vp._pair(docs, css, "control", True)


if __name__ == "__main__":
    unittest.main()
