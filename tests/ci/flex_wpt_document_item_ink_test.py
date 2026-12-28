"""Document panels keep the native layout gate and their own paint inputs."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from flex_wpt_support import document_item_ink_checks as checks, document_item_ink_text as text, evaluate, protocol


def root():
    word = dict(text_em=12, text_char_0=65)
    a = dict(flex=True, children=[dict(children=[word])])
    run = dict(word, text_anonymous=True)
    b = dict(flex=True, children=[dict(children=[dict(flex=True, children=[run])])])
    return dict(kind="flows", name="flexbox-root-node-001a.html", text="A", boxes=[a, b],
                comparison="document-item", surface=dict(document_item="root"))


class DocumentPaint(unittest.TestCase):
    def test_two_authored_trees_do_not_share_geometry(self):
        c = root()
        subject, other = protocol.requests(c)
        self.assertTrue(subject.startswith("panel document_item root "))
        self.assertIn("text_anonymous 1", other)
        self.assertEqual(protocol.requests(dict(c, expected=None)), [subject, other])
        c["boxes"][1]["width"] = 640
        changed = protocol.requests(c)
        self.assertEqual(changed[0], subject)
        self.assertNotEqual(changed[1], other)

    def test_coverage_and_layout_both_gate_the_verdict(self):
        stream = "|1 G 41 1 11 1 1 1 0 0 0 ff"
        line = "0 0 800 24 10 0 16 24 "
        a = ("ok", line + "10 0 16 24" + stream)
        b = ("ok", line + "10 0 16 24 10 0 16 24" + stream)
        self.assertEqual(evaluate.compare(root(), [a, b])["status"], "passed")
        changed = evaluate.compare(root(), [("ok", a[1][:-2]+"80"), b])
        self.assertFalse(changed["document_item_ink"]["match"])
        self.assertEqual(changed["status"], "failed")
        shifted = evaluate.compare(root(), [("ok", line + "12 0 16 24"+stream), b])
        self.assertTrue(shifted["document_item_ink"]["match"])
        self.assertEqual(shifted["status"], "failed")
        with self.assertRaises(ValueError):
            evaluate.compare(root(), [a, ("ok", b[1].replace("G 41", "G 42"))])

    def test_frame_background_needs_both_blank_assets_and_clips(self):
        child = dict(svg_no_ratio=True, image_width=300, image_height=150, clip_overflow=True)
        c = dict(kind="flows", comparison="document-item", name="flexbox-iframe-intrinsic-size-001.html",
                 surface=dict(document_item="iframe"), boxes=[dict(flex=True, children=[child, child])],
                 colors=[255, 32768], expected=[[0, 0, 12, 10, 255], [12, 0, 12, 10, 32768]])
        self.assertEqual(protocol.requests(c), protocol.requests(dict(c, expected=None)))
        raw = ("0 0 24 10 0 0 12 10 12 0 12 10|2 R 0 0 12 10 0 0 255 R 12 0 12 10 0 128 0|"
               "1 300 150 0 0 12 10 0 0 12 10 0 0 12 10 1 300 150 12 0 12 10 12 0 12 10 12 0 12 10")
        result = evaluate.compare(c, [("ok", raw)])
        self.assertEqual(result["status"], "passed")
        self.assertEqual(len(result["document_item_ink"]["subject"]["images"]), 2)
        for invalid in (raw[:-1]+"1", raw.replace("300", "299"), raw.split("1 300")[0]):
            with self.assertRaises(ValueError):
                evaluate.compare(c, [("ok", invalid)])

    def test_auto_margins_do_not_substitute_for_column_words(self):
        c = dict(kind="flows", comparison="document-item", name="flexbox_columns-flexitems-2.html",
                 surface=dict(document_item="columns"), boxes=[dict(children=[{}]), dict(measure_text=True)],
                 colors=[255, 0xffff00], control_colors=[255, 0xffff00], text=["a b", "ahem", 10])
        self.assertEqual(protocol.requests(c), protocol.requests(dict(c, control_colors=None)))
        a = ("ok", "0 0 784 10 377 0 30 10|5 R 0 0 784 10 0 0 255 R 377 0 30 10 255 255 0 "
                   "R 387 0 10 10 0 255 0 R 377 0 10 10 0 0 0 R 397 0 10 10 0 0 0")
        raw = "0 0 30 10|2 R 0 0 10 10 0 0 0 R 20 0 10 10 0 0 0"
        self.assertEqual(evaluate.compare(c, [a, ("ok", raw)])["status"], "passed")
        shift = evaluate.compare(c, [a, ("ok", raw.replace("R 20", "R 21"))])
        self.assertEqual((shift["status"], shift["differing_pixels"]), ("failed", 0))

    def test_actual_clusters_identify_spaces_after_ligatures(self):
        raw = "1 G 66692041 3 1 0 1 1 0 0 0 80 2 0 1 1 0 0 0 00 3 0 1 1 0 0 0 ff"
        ranges = "3 0 2 2 1 3 1"
        _, clusters = text.label(raw, ranges, "fi A")
        self.assertEqual(clusters, [[0, 2], [2, 1], [3, 1]])
        for bad in (raw.replace("80", "00"), raw.replace(" 00 ", " 80 "), raw.replace("ff", "00")):
            with self.assertRaises(ValueError):
                text.label(bad, ranges, "fi A")
        with self.assertRaises(ValueError):
            text.label(raw, "3 0 2 3 1 3 1", "fi A")

    def test_editor_ink_is_not_moved_to_the_exported_baseline(self):
        report = dict(rectangles=[dict(bounds=[20, 3, 1, 17])])
        checks._editor(report, "105 0 86 105 34 3 15", [[], [0, 86]])
        self.assertEqual(report["editor"]["value_delta"], -90)
        self.assertEqual(report["editor"]["value_origin"], [34, 3])
        with self.assertRaises(ValueError):
            checks._editor(report, "105 0 86 102 34 3 15", [[], [0, 86]])


if __name__ == "__main__":
    unittest.main()
