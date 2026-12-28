"""A green reference alone cannot detect an expanded row or hidden red paint."""
from contextlib import redirect_stdout
from hashlib import sha256
from io import StringIO
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
import grid_parallel_break_wpt as wpt

REF = '<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">'
PERCENT = REF + """
  <div style="columns:2;width:100px;gap:0;background:red">
    <div style="display:grid">
      <div style="min-height:100px"><div style="height:200%;background:green"></div></div>
    </div>
  </div>"""
LIMIT = REF + """
  <div style="columns:2;column-fill:auto">
    <div style="display:grid">
      <div style="width:100px;max-height:50px">
        <div style="height:50px;background:green"></div>
        <div style="height:50px;background:red"></div>
      </div>
    </div>
    <div style="position:relative;width:100px;height:50px;background:green"></div>
  </div>"""


class ParallelBreak(unittest.TestCase):
    def test_only_two_standalone_pins(self):
        dev = ROOT / "scripts/dev"
        for path in [dev / "grid_wpt.py", *(dev / "grid_wpt_support").glob("*.py"),
                     *(p for p in dev.glob("grid*break_wpt.py") if p.name != "grid_parallel_break_wpt.py")]:
            self.assertNotIn("grid_parallel_break_wpt", path.read_text(encoding="utf-8"))
        self.assertLessEqual(len(Path(wpt.__file__).read_text(encoding="utf-8").splitlines()), 110)
        self.assertEqual(set(wpt.PIN), {1, 2})
        with (patch.object(wpt.common, "check_reference") as check,
              patch.object(wpt.common, "source", side_effect=[PERCENT, LIMIT]) as load):
            wpt.panels(ROOT, None)
        check.assert_called_once_with(ROOT)
        names = ["grid-item-infinite-expansion.html", "grid-item-overflow-001.html"]
        for n, (name, call) in enumerate(zip(names, load.call_args_list, strict=True), 1):
            self.assertEqual(call.args, ("css/css-break/grid/" + name, wpt.PIN[n], ROOT, None))

    def test_percentage_does_not_inflate_intrinsic_extent(self):
        case = wpt.frame(PERCENT)
        row = dict(page=100, columns=2, extent=100, overflow=200, size=[50, 100], limits=[100, -1], percent=200,
                   rows=[100], sibling=[], items=[[0, 0, 50, 100], [0, 0, 50, 200]],
                   clips=[[0, 0, 0, 50, 100, 0, 0], [0, 0, 100, 50, 100, 1, 0]],
                   rects=[[0, 0, 0, 50, 100, 1], [1, 0, 0, 50, 100, 1]])
        self.assertEqual(wpt.compare(case, row), 0)
        self.assertEqual(wpt.compare(case, dict(row, rects=row["rects"][:-1])), 5000)
        for change in (dict(extent=200), dict(overflow=100), dict(percent=0), dict(limits=[0, -1]),
                       dict(columns=1), dict(rows=[200]), dict(items=row["items"][:1]), dict(clips=row["clips"][:1])):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(row, **change))
        other = wpt.frame(PERCENT.replace("min-height:100px", "min-height:80px").replace("200%", "250%"))
        self.assertEqual(other.expected["extent"], 80)
        self.assertEqual(other.expected["overflow"], 200)
        self.assertEqual(wpt.compare(other, other.expected), 0)

    def test_sibling_paints_after_the_overflowing_red_block(self):
        case = wpt.frame(LIMIT)
        rects = [[0, 0, 0, 100, 50, 1], [0, 0, 50, 100, 50, 0], [0, 0, 50, 100, 50, 1]]
        row = dict(page=100, columns=1, extent=50, overflow=100, size=[100, 50], limits=[0, 50], percent=0,
                   rows=[50], sibling=[0, 50, 100, 50], items=[[0, 0, 100, 50], [0, 0, 100, 50], [0, 50, 100, 50]],
                   clips=[[0, 0, 0, 100, 100, 0, 0]], rects=rects)
        self.assertEqual(wpt.compare(case, row), 0)
        self.assertEqual(wpt.compare(case, dict(row, rects=rects[:-1])), 5000)
        self.assertEqual(wpt.compare(case, dict(row, rects=rects[::-1])), 5000)
        for change in (dict(extent=100), dict(overflow=50), dict(sibling=[0, 100, 100, 50]), dict(percent=False),
                       dict(clips=[[0, 0, 0, 100, 50, 0, 0]]), dict(rects=rects[::2]), dict(rects=rects + [rects[2]])):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(row, **change))
        other = wpt.frame(LIMIT.replace("max-height:50px", "max-height:40px"))
        self.assertEqual(other.expected["sibling"], [0, 40, 100, 50])
        self.assertEqual(wpt.compare(other, other.expected), 1000)

    def test_unexpected_hosts_and_styles_rejected(self):
        for source, before, after in ((PERCENT, "match", "mismatch"), (PERCENT, "gap:0", "gap:1px"),
                                      (PERCENT, "200%", "200px"), (PERCENT, "min-height", "height"),
                                      (PERCENT, "200%", "100%"), (LIMIT, "column-fill:auto", "column-fill:balance"),
                                      (LIMIT, "relative", "absolute"), (LIMIT, "background:red", "background:green"),
                                      (LIMIT, "max-height", "height"), (LIMIT, "display:grid", "display:grid;overflow:clip")):
            with self.assertRaises(ValueError):
                wpt.frame(source.replace(before, after))

    def test_cli_rejects_digest_drift_and_same_pixels_with_wrong_extent(self):
        page = PERCENT.encode()
        with (patch.object(wpt, "PIN", {1: sha256(page).hexdigest()}),
              patch.object(wpt.common, "check_reference"),
              patch.object(sys, "argv", ["probe", "--wpt-root", str(ROOT), "--fixtures", str(ROOT)])):
            for ok in (True, False):
                row = dict(wpt.frame(PERCENT).expected, id=1, extent=100 if ok else 200)
                with (patch.object(Path, "read_bytes", return_value=page),
                      patch.object(wpt.common, "native", return_value=[row]) as native,
                      redirect_stdout(StringIO()) as output):
                    self.assertEqual(wpt.main(), 0 if ok else 1)
                native.assert_called_once_with("grid_parallel_break_wpt_test", "CGPUI_GRID_PARALLEL_BREAK_RESULT")
                report = json.loads(output.getvalue())
                self.assertTrue(report["supplemental"])
                self.assertEqual(report["passed"], ok)
                self.assertEqual("error" in report["cases"][0], not ok)
            with patch.object(Path, "read_bytes", return_value=page + b" "), self.assertRaisesRegex(ValueError, "digest"):
                wpt.panels(ROOT, ROOT)
