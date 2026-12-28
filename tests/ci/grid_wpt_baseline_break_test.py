"""The reference cannot distinguish item-edge synthesis from the real inline baselines."""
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
import grid_baseline_break_wpt as wpt

SOURCE = """<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
<div style="position:relative;width:100px;height:100px;columns:2;column-gap:0;background:red">
  <div style="display:grid;align-items:baseline;line-height:0;grid-template-columns:auto auto">
    <div style="height:150px;background:green">
      <span style="display:inline-block;height:10px"></span>
    </div>
    <div style="height:200px;background:green">
      <span style="display:inline-block;height:60px"></span>
    </div>
  </div>
  <div style="position:absolute;width:25px;height:50px;top:0;left:0;background:green"></div>
</div>"""


def actual():
    return dict(id=8, columns=2, extent=200, overflow=200, forced=[], baseline=60,
                box=[0, 0, 50, 200], rows=[[0, 200]], tracks=[[0, 25], [25, 25]],
                items=[[0, 50, 25, 150], [25, 0, 25, 200]], spans=[[0, 50, 0, 10], [25, 0, 0, 60]],
                clips=[[0, 0, 50, 25, 50, 0, 50], [0, 0, 100, 25, 100, 1, 0],
                       [1, 25, 0, 25, 100, 0, 0], [1, 25, 100, 25, 100, 1, 0]],
                rects=[[0, 0, 50, 25, 50], [1, 0, 0, 25, 100], [0, 25, 0, 25, 100], [1, 25, 0, 25, 100]])


class BaselineBreak(unittest.TestCase):
    def test_independent_supplement(self):
        dev = ROOT / "scripts/dev"
        for path in [dev / "grid_wpt.py", *(dev / "grid_wpt_support").glob("*.py"),
                     *(p for p in dev.glob("grid*break_wpt.py") if p.name != "grid_baseline_break_wpt.py")]:
            self.assertNotIn("grid_baseline_break_wpt", path.read_text(encoding="utf-8"))
        self.assertEqual(set(wpt.PIN), {8})
        self.assertTrue(wpt.PIN.keys().isdisjoint(wpt.common.PIN))
        code = Path(wpt.__file__).read_text(encoding="utf-8")
        self.assertLessEqual(len(code.splitlines()), 140)
        for name in ("common.run(", "common.compare(", "common.source(", "common.check_reference("):
            self.assertIn(name, code)

    def test_reject_synthesis_despite_identical_paint(self):
        case = wpt.frame(SOURCE)
        self.assertEqual(wpt.compare(case, actual()), 0)
        with self.assertRaisesRegex(ValueError, "baseline"):
            wpt.compare(case, dict(actual(), baseline=200))
        changed = wpt.frame(SOURCE.replace("10px", "25px").replace("60px", "75px"))
        self.assertEqual(changed.panel, case.panel)
        self.assertEqual(changed.clips, case.clips)
        with self.assertRaisesRegex(ValueError, "baseline"):
            wpt.compare(changed, actual())
        with self.assertRaisesRegex(ValueError, "spans"):
            wpt.compare(changed, dict(actual(), baseline=75))
        self.assertEqual(wpt.compare(changed, dict(actual(), baseline=75,
                                                  spans=[[0, 50, 0, 25], [25, 0, 0, 75]])), 0)

    def test_require_continuous_geometry_and_clip_ownership(self):
        case = wpt.frame(SOURCE)
        row = actual()
        for change in (dict(rows=[[0, 150]]), dict(tracks=[[0, 50]]), dict(items=row["items"][::-1]),
                       dict(spans=[[0, 50, False, 10], [25, 0, 0, 60]]), dict(overflow=201),
                       dict(forced=[1]), dict(clips=row["clips"][::-1]), dict(clips=row["clips"][:-1])):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(row, **change))
        self.assertEqual(wpt.compare(case, dict(row, clips=row["clips"][::-1], rects=row["rects"][::-1])), 0)
        self.assertEqual(wpt.compare(case, dict(row, rects=row["rects"][1:])), 1250)
        with self.assertRaisesRegex(ValueError, "overlap"):
            wpt.compare(case, dict(row, rects=[[0, 0, 0, 25, 100], *row["rects"][1:]]))

    def test_only_empty_inline_blocks(self):
        for bad in (SOURCE.replace("inline-block", "block"), SOURCE.replace("span", "div"),
                    SOURCE.replace("</span>", "A</span>"), SOURCE.replace("10px", "10px;width:1px"),
                    SOURCE.replace("baseline", "end"), SOURCE.replace("line-height:0", "line-height:1")):
            with self.assertRaises(ValueError):
                wpt.frame(bad)

    def test_cli_and_digest(self):
        page = SOURCE.encode()
        with (patch.object(wpt, "PIN", {8: sha256(page).hexdigest()}),
              patch.object(wpt.common, "check_reference") as check,
              patch.object(sys, "argv", ["probe", "--wpt-root", str(ROOT), "--fixtures", str(ROOT)])):
            for passed in (True, False):
                row = dict(actual(), baseline=60 if passed else 200)
                with (patch.object(Path, "read_bytes", return_value=page),
                      patch.object(wpt.common, "native", return_value=[row]) as native,
                      redirect_stdout(StringIO()) as out):
                    self.assertEqual(wpt.main(), 0 if passed else 1)
                native.assert_called_once_with("grid_baseline_break_wpt_test", "CGPUI_GRID_BASELINE_BREAK_RESULT")
                check.assert_called_with(ROOT)
                report = json.loads(out.getvalue())
                self.assertTrue(report["supplemental"])
                self.assertEqual(report["passed"], passed)
                self.assertEqual("error" in report["cases"][0], not passed)
            with patch.object(Path, "read_bytes", return_value=page + b" "), self.assertRaisesRegex(ValueError, "digest"):
                wpt.panels(ROOT, ROOT)
