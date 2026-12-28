"""A clipped host must not resize the Grid or create trailing column rules."""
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
import grid_host_break_wpt as wpt

PAGE = """<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
  <div style="columns:5;column-gap:20px;column-rule:20px solid green;column-fill:auto;width:180px;height:100px">
    <div style="overflow:clip;height:300px">
      <div style="display:grid">
        <div style="height:300px;background:green"></div>
        <div style="height:200px;background:red"></div>
        <div style="break-before:column;height:10px;background:red"></div>
      </div>
    </div>
  </div>"""


class HostBreak(unittest.TestCase):
    def test_standalone_pin_and_reference(self):
        dev = ROOT / "scripts/dev"
        for path in [dev / "grid_wpt.py", *(dev / "grid_wpt_support").glob("*.py"),
                     *(p for p in dev.glob("grid*break_wpt.py") if p.name != "grid_host_break_wpt.py")]:
            self.assertNotIn("grid_host_break_wpt", path.read_text(encoding="utf-8"))
        self.assertEqual(set(wpt.PIN), {7})
        self.assertLessEqual(len(Path(wpt.__file__).read_text(encoding="utf-8").splitlines()), 90)
        with (patch.object(wpt.common, "check_reference") as reference,
              patch.object(wpt.common, "source", return_value=PAGE) as load):
            wpt.panels(ROOT, None)
        reference.assert_called_once_with(ROOT)
        load.assert_called_once_with("css/css-break/grid/grid-container-fragmentation-007.html",
                                     wpt.PIN[7], ROOT, None)

    def test_clipped_ancestor_does_not_cap_grid_size(self):
        case = wpt.frame(PAGE)
        actual = dict(clip_extent=300, size=[20, 510], extent=510, overflow=300, columns=3, forced=[2],
                      rows=[300, 200, 10], items=[[0, 0, 20, 300], [0, 300, 20, 200], [0, 500, 20, 10]],
                      colors=[1, 0, 0], clips=[[0, 0, 100*i, 20, 100, i, 0] for i in range(3)],
                      rects=[[i, 0, 0, 20, 100, 1] for i in range(3)])
        self.assertEqual(wpt.compare(case, actual), 0)
        # No item ink: only two green 20x100 rules remain, not four.
        self.assertEqual(wpt.compare(case, dict(actual, rects=[])), 6000)
        rects, clips = actual["rects"], actual["clips"]
        self.assertEqual(wpt.compare(case, dict(actual, rects=rects + [[2, 0, 0, 20, 50, 0]])), 1000)
        for change in (dict(columns=4), dict(extent=300), dict(size=[20, 300]), dict(clip_extent=299),
                       dict(overflow=510), dict(rows=[300]), dict(items=actual["items"][:1]), dict(forced=[]),
                       dict(colors=[1, 1, 1]), dict(colors=[True, 0, 0]), dict(clips=clips[:-1]),
                       dict(clips=clips + [[1, 0, 300, 20, 100, 3, 0]]), dict(rects=rects[::-1]),
                       dict(rects=rects + [rects[-1]]), dict(rects=rects + [[3, 0, 0, 20, 100, 0]])):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(actual, **change))

    def test_clip_is_projected_after_breaks(self):
        case = wpt.frame(PAGE.replace("overflow:clip;height:300px", "overflow:clip;height:250px")
                         .replace("height:200px", "height:170px"))
        row = case.expected
        self.assertEqual(row["size"], [20, 480])
        self.assertEqual(row["extent"], 510)  # Last item starts at 500 after the forced break.
        self.assertEqual(row["overflow"], 250)
        self.assertEqual(row["clips"][-1], [0, 0, 200, 20, 50, 2, 0])
        self.assertEqual(wpt.compare(case, row), 1000)

    def test_unsupported_host_or_grid_fails_closed(self):
        for before, after in (("match", "mismatch"), ("columns:5", "columns:4"), ("solid green", "solid red"),
                              ("column-fill:auto", "column-fill:balance"), ("overflow:clip", "overflow:hidden"),
                              ("display:grid", "display:grid;overflow:clip;max-height:300px"),
                              ("break-before:column", "break-before:page"), ("break-before:column;", ""),
                              ("background:red", "background:blue"), ("height:10px", "height:0px")):
            with self.assertRaises(ValueError):
                wpt.frame(PAGE.replace(before, after))

    def test_cli_reports_wrong_extent_and_checks_digest(self):
        page = PAGE.encode()
        with (patch.object(wpt, "PIN", {7: sha256(page).hexdigest()}),
              patch.object(wpt.common, "check_reference"),
              patch.object(sys, "argv", ["probe", "--wpt-root", str(ROOT), "--fixtures", str(ROOT)])):
            for ok in (True, False):
                row = dict(wpt.frame(PAGE).expected, id=7, extent=510 if ok else 300)
                with (patch.object(Path, "read_bytes", return_value=page),
                      patch.object(wpt.common, "native", return_value=[row]) as native,
                      redirect_stdout(StringIO()) as output):
                    self.assertEqual(wpt.main(), 0 if ok else 1)
                native.assert_called_once_with("grid_host_break_wpt_test", "CGPUI_GRID_HOST_BREAK_RESULT")
                report = json.loads(output.getvalue())
                self.assertTrue(report["supplemental"])
                self.assertEqual(report["passed"], ok)
                self.assertEqual("error" in report["cases"][0], not ok)
            with patch.object(Path, "read_bytes", return_value=page + b" "), self.assertRaisesRegex(ValueError, "digest"):
                wpt.panels(ROOT, ROOT)
