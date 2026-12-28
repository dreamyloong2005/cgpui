"""Tests of native geometry vs pinned check-layout-th.js assertion replay."""
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
from grid_wpt_support import geometry, measurements, wpt_replay


class ReplayTest(unittest.TestCase):
    def measured(self, padding="4"):
        nodes = [
            dict(tag="div", parent=-1, line=1, text="", attrs={}),
            dict(tag="div", parent=0, line=2, text="", attrs={
                "data-expected-width": "30", "data-expected-client-width": "28",
                "data-expected-padding-left": padding,
                "data-expected-bounding-client-rect-height": "10.9"}),
        ]
        styles = [{"display": "grid", "selected": True, "position": "relative"},
                  {"padding-left": "4px", "border-left-width": "2px"}]
        case, = measurements.Layout(nodes, styles).cases()
        case.update(file="case.html", **geometry.compare_bounds(
            case, "0 0 30 10 0 0 30 10:" + "0 " * 15 + "6"))
        return case

    def test_authored_strings_and_per_accessor_adjustments(self):
        case = self.measured("4.0")
        self.assertEqual(case["status"], "failed")
        difference, = case["differences"]
        self.assertEqual((difference["actual"], difference["authored"]), ("4", "4.0"))
        row, = wpt_replay._rows([case])
        self.assertEqual(row[2], [
            [1, "data-expected-width", "30", None, 0],
            [1, "data-expected-client-width", "28", None, -2],
            [1, "data-expected-padding-left", "4.0", None, -2],
            [1, "data-expected-bounding-client-rect-height", "10.9", None, 0]])
        self.assertEqual(self.measured()["status"], "passed")
        # The replay host never sees the first comparison's results.
        case.update(status="passed", differences=[])
        self.assertEqual(list(wpt_replay._rows([case])), [row])

    def test_independent_results_cannot_overrule_each_other(self):
        cases = [self.measured(), self.measured("4.0"), self.measured("4.0")]
        wpt_replay.reconcile(cases, dict(status=0, count=12, read=12,
                                        failures=[[3, "height"], [6, "padding-left"]]))
        self.assertEqual([c["status"] for c in cases], ["failed"] * 3)
        self.assertEqual(cases[0]["replay_disagreement"], [3])
        self.assertEqual(cases[1]["wpt_messages"], [[2, "padding-left"]])
        self.assertNotIn("replay_disagreement", cases[1])
        self.assertEqual(cases[2]["replay_disagreement"], [2])

    def test_scroll_extent_is_separate_from_border_and_client_dimensions(self):
        attrs = {"data-expected-scroll-width": "71", "data-expected-scroll-height": "200",
                 "data-expected-client-width": "34", "data-expected-width": "36"}
        node = dict(tag="div", parent=-1, line=1, text="", attrs=attrs)
        style = {"display": "grid", "selected": True, "border-left-width": "2px"}
        case, = measurements.Layout([node], [style]).cases()
        prefix = "0 0 34 45:" + "0 " * 8
        for missing in ("", ":71", ":nan 200", ":71 200 -1", ":71 -200"):
            with self.assertRaises(ValueError):
                geometry.compare_bounds(case, prefix + missing)
        case.update(geometry.compare_bounds(case, prefix + ":70.5 200"))
        self.assertEqual(case["status"], "passed")
        row, = wpt_replay._rows([case])
        self.assertEqual(row[3], [70.5, 200])
        self.assertEqual(geometry.compare_bounds(case, prefix + ":70.4 200")["status"], "failed")
        del case["scroll_size"]
        with self.assertRaises(ValueError):
            list(wpt_replay._rows([case]))

    def test_missing_comparison_or_invalid_indices_never_replay(self):
        case = self.measured()
        del case["differences"]
        with self.assertRaises(ValueError):
            wpt_replay.verify(ROOT, {"case.html": {"type": "geometry"}}, [case], None)
        for value in (0.0, True, 2, -1):
            case["checks"][0]["index"] = value
            with self.assertRaises(ValueError):
                list(wpt_replay._rows([case]))

    def test_total_offsets_add_separately_rounded_client_edges(self):
        nodes = [dict(tag="div", parent=-1, line=1, text="", attrs={}),
                 dict(tag="div", parent=0, line=2, text="",
                      attrs={"data-total-x": "5", "data-total-y": "3"})]
        styles = [{"display": "grid", "selected": True, "position": "relative"},
                  {"border-left-width": "2.4px", "border-top-width": "1px"}]
        case, = measurements.Layout(nodes, styles).cases()
        case.update(geometry.compare_bounds(case, "0 0 10 10 3.4 2 5 5:" + "0 " * 16))
        self.assertEqual(case["status"], "passed")
        row, = wpt_replay._rows([case])
        self.assertEqual(row[2][0], [1, "data-total-x", "5", None, 0, 2.4])

    def test_no_empty_partial_or_ambiguous_run_can_pass(self):
        complete = dict(status=0, count=4, read=4, failures=[])
        for invalid in (dict(status=1), dict(status=False), dict(count=3), dict(read=2),
                        dict(count=4.0), dict(read=4.0), dict(failures={}), dict(failures=[1]),
                        dict(failures=[[4, "unknown"]]), dict(failures=[[1, "a"], [1, "b"]])):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                wpt_replay.reconcile([self.measured()], {**complete, **invalid})
        with self.assertRaises(ValueError):
            wpt_replay.reconcile([], dict(status=0, count=0, read=0, failures=[]))

    def test_replay_requires_host_and_pinned_sources(self):
        case = self.measured()
        wpt_replay.verify(ROOT, {"case.html": {"type": "geometry"}}, [case], None)
        self.assertEqual(case["status"], "unsupported")
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            for name in wpt_replay.SCRIPTS:
                (folder / name).write_text("changed")
                with self.assertRaises(ValueError):
                    wpt_replay._script(folder, name)

    def test_inert_data_even_for_hostile_text(self):
        with patch.object(wpt_replay, "_script", return_value=""):
            page = wpt_replay.page(ROOT, [["</script><script>alert(1)</script>"]])
        self.assertNotIn("</script><script>alert", page)
        self.assertIn("default-src 'none'", page)


if __name__ == "__main__":
    unittest.main()
