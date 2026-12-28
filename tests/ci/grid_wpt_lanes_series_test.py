"""Native frame geometry must be checked even when the fills match."""
from pathlib import Path
from tempfile import TemporaryDirectory
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import lanes_series, reftest


def frames():
    nodes = [dict(parent=i, attrs={}, text="", line=1, tag="div") for i in (-1, 0, -1, 2)]
    root = {"display": "grid-lanes", "margin-left": "8px", "margin-right": "4px",
            "padding-left": "2px", "grid-template-columns": "20px"}
    leaf = {"height": "12px", "background-color": "rgb(1, 2, 3)"}
    return nodes, [root, leaf, root, leaf], [dict(root, display="grid"), leaf] * 2


def collect(nodes, styles, ref):
    return lanes_series.requests(nodes, styles, nodes, ref, "ref", True, reftest.build, reftest.caption)


class FrameTest(unittest.TestCase):
    def test_html_preserves_editable_state(self):
        with TemporaryDirectory() as temp:
            root = Path(temp)
            html = root / "empty.html"
            html.write_text('<div contenteditable="true"></div><div contenteditable="false"></div>',
                            encoding="utf8")
            tree = reftest.source(html, root)["nodes"]
            self.assertEqual([n["attrs"].get("contenteditable") for n in tree], ["true", "false"])

    def test_empty_editing_strut_and_noneditable_zero_advance(self):
        nodes = [dict(parent=-1, attrs={"contenteditable": state}, text="", line=1, tag="div")
                 for state in ("true", "false")]
        root = {"display": "grid-lanes", "background-color": "rgb(128, 128, 128)"}
        active, blank = collect(nodes, [root]*2, [dict(root, display="grid")]*2)
        self.assertIs(active["context"]["empty_editable"], True)
        self.assertNotIn("height", active["context"])
        self.assertIs(blank["context"]["empty_editable"], False)
        filled = "800 20 : 0 0 800 20 128 128 128"
        zero = "800 0 : "
        for case, good, bad in ((active, filled, zero), (blank, zero, filled)):
            self.assertEqual(reftest.compare(case, good, [("ok", good)])["status"], "passed")
            self.assertEqual(reftest.compare(case, bad, [("ok", bad)])["status"], "failed")
            self.assertEqual(reftest.compare(case, "", [("ok", good)])["status"], "failed")
        line = filled.replace("20", "18.625")
        self.assertEqual(reftest.compare(active, line, [("ok", line)])["status"], "passed")
        clipped = line.replace("0 0 800", "0 0 799")
        self.assertEqual(reftest.compare(active, clipped, [("ok", clipped)])["status"], "failed")

    def test_auto_width_and_independent_native_bounds(self):
        requests = collect(*frames())
        self.assertEqual([r["frame_index"] for r in requests], [0, 1])
        for c in requests:
            self.assertEqual(c["context"]["width"], 786)
            self.assertEqual(c["reference_case"]["context"]["width"], 786)
            paint = "788 12 : 2 0 20 12 1 2 3"
            refs = [("ok", paint)]
            self.assertEqual(reftest.compare(c, paint, refs)["status"], "passed")
            for bad in ("788 13", "787 12", "0 12", "nan 12"):
                res = reftest.compare(c, paint.replace("788 12", bad), refs)
                self.assertEqual(res["status"], "failed")
            self.assertEqual(reftest.compare(c, paint.replace("20", "19"), refs)["status"], "failed")

    def test_ambiguous_placement(self):
        nodes, styles, ref = frames()
        ref[2] = dict(ref[2], **{"margin-top": "10px"})
        with self.assertRaisesRegex(ValueError, "margins"):
            collect(nodes, styles, ref)
        nodes[3]["parent"] = 1
        with self.assertRaisesRegex(ValueError, "parent"):
            collect(nodes, styles, ref)

    def test_transparent_block_width_is_source_specific(self):
        nodes, styles, ref = frames()
        styles[0] = dict(styles[0], width="40px")
        test = collect(nodes, styles, ref)[0]
        paint = "12 : 2 0 20 12 1 2 3"
        refs = [("ok", "788 " + paint)]
        self.assertEqual(reftest.compare(test, "42 " + paint, refs)["status"], "passed")
        self.assertEqual(reftest.compare(test, "43 " + paint, refs)["status"], "failed")

    def test_visible_and_contained_paint(self):
        check = collect(*frames())[0]
        data = "788 10 : 0 0 40 11 1 2 3"
        self.assertEqual(reftest.compare(check, data, [("ok", data)])["status"], "unsupported")
        self.assertEqual(reftest.compare(check, data, [("ok", data.replace("11", "10"))])["status"], "failed")
        self.assertEqual(reftest.compare(check, "40 10 : ", [("ok", data)])["status"], "failed")
