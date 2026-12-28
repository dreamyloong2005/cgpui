"""The authored getter, the external flow and the entire paint must all agree."""
from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts/dev"))
from grid_wpt_support import protocol, reftest, track_frames


def result(value="subgrid [x] []", geometry="10 10 8", ink="0 0 10 10 1 2 3"):
    return f"{geometry}:{protocol.encode(value)}:{ink}"


class TrackFramesTest(unittest.TestCase):
    def setUp(self):
        self.ns = [dict(tag="div", parent=p, attrs={}, text="", line=i+1, space_before=True)
                   for i, p in enumerate((-1, 0, 1))]
        self.css = [{"display": "inline-grid", "grid-template-columns": "10px"},
                    {"display": "grid", "grid-template-columns": "subgrid [x] []"},
                    {"background-color": "rgb(1, 2, 3)", "height": "10px"}]
        self.ref = deepcopy(self.css)
        self.ref[1]["grid-template-columns"] = "subgrid"
        self.read = dict(index=1, line=77, property="grid-template-columns", expected="subgrid [x] []")

    def rows(self, reads=None):
        return track_frames.requests(self.ns, self.css, self.ns, self.ref, "ref.html",
                                     [self.read] if reads is None else reads, True)

    def test_same_native_input_regardless_of_oracle(self):
        row, = self.rows()
        self.assertEqual(row["line"], 77)
        self.assertTrue(row["context"]["read_nested"])
        self.assertFalse(row["context"]["read_rows"])
        other, = self.rows([dict(self.read, expected="wrong value")])
        self.assertEqual(protocol.request(0, row), protocol.request(0, other))
        refs = [("ok", result("10px"))]
        self.assertEqual(reftest.compare(row, result(), refs)["status"], "passed")
        self.assertEqual(reftest.compare(other, result(), refs)["status"], "failed")
        self.ref[1] = self.css[1]
        with self.assertRaises(ValueError):
            self.rows()

    def test_bad_paint_getter_size_and_baseline_do_not_pass(self):
        row, = self.rows()
        for bad in ("", "10 10:ff:", result("subgrid [x]"), result(ink=""), result(ink="0 0 9 10 1 2 3"),
                    result(geometry="11 10 8"), result(geometry="10 10 9"), result(geometry="10 nan 8"),
                    result(ink="0 0 801 10 1 2 3"), result(ink="0 0 10 10 256 2 3")):
            with self.subTest(bad=bad):
                self.assertEqual(reftest.compare(row, bad, [("ok", result())])["status"], "failed")
        for refs in ([], [("error", result())], [("ok", "")], [("ok", result())]*2):
            self.assertEqual(reftest.compare(row, result(), refs)["status"], "failed")

    def test_unmodeled_flow_and_missing_reads_fail_closed(self):
        for reads in ([], [self.read]*2, [dict(self.read, index=2)]):
            with self.assertRaises(ValueError):
                self.rows(reads)
        for key, value in (("vertical-align", "top"), ("margin-left", "1px"), ("display", "grid")):
            self.ref[0][key] = value
            with self.assertRaises(ValueError):
                self.rows()
            self.ref[0] = dict(self.css[0])
        self.ns[-1]["text"] = "x"
        with self.assertRaises(ValueError):
            self.rows()

    def test_visible_diagnostics_are_not_discarded(self):
        node = dict(self.ns[0], attrs={"id": "report"})
        args = [*self.ns, node], [*self.css, {"height": "1px"}], self.ns, self.ref
        with self.assertRaises(ValueError):
            track_frames.requests(*args, "ref", [dict(self.read, index=0)], True)
        args[1][-1] = {"white-space": "pre-wrap"}
        row, = track_frames.requests(*args, "ref", [dict(self.read, index=0)], True)
        self.assertFalse(row["context"]["read_nested"])


if __name__ == "__main__":
    unittest.main()
