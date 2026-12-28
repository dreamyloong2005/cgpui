"""Negative top margins must paint above both tentative CSS Break columns."""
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
import grid_margin_break_wpt as wpt

LEAF = '<div style="background:green;margin-top:-10px;height:100px"></div>'
SOURCE = f"""<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
    <div style="background:red;width:100px;height:100px;display:flow-root">
      <div style="margin-top:10px;height:90px;columns:2;column-gap:0">
        <div style="display:grid;grid-template:90px 90px / 50px">
          <div>{LEAF}</div>{LEAF}
        </div>
      </div>
    </div>"""


def actual():
    return dict(id=27, tentative=True, columns=2, page=90, extent=180, overflow=180, size=[50, 180],
                rows=[[0, 90], [90, 90]], boxes=[[0, 0, 0, 50, 90], [-10, 0, 0, 50, 90], [-10, 0, 90, 50, 90]],
                clips=[[0, 0, -10, 50, 100, 0, -10], [1, 0, 80, 50, 100, 1, -10]],
                rects=[[0, 0, 0, -10, 50, 100], [1, 1, 0, -10, 50, 100]])


class MarginBreak(unittest.TestCase):
    def test_tentative_supplement_only(self):
        dev = ROOT / "scripts/dev"
        for path in [dev / "grid_wpt.py", *(dev / "grid_wpt_support").glob("*.py"),
                     *(p for p in dev.glob("grid*break_wpt.py") if p.name != "grid_margin_break_wpt.py")]:
            self.assertNotIn("grid_margin_break_wpt", path.read_text(encoding="utf-8"))
        self.assertEqual(set(wpt.PIN), {27})
        self.assertNotIn(27, wpt.common.PIN)
        code = Path(wpt.__file__).read_text(encoding="utf-8")
        self.assertLessEqual(len(code.splitlines()), 110)
        self.assertIn("tentative", wpt.__doc__)
        for shared in ("common.check_reference(", "common.source(", "common.compare(", "common.run("):
            self.assertIn(shared, code)
        native = (ROOT / "tests/ui/grid_margin_break_wpt_test.cpp").read_text(encoding="utf-8")
        self.assertLessEqual(len(native.splitlines()), 130)
        self.assertIn("paint_grid_fragment_slice(", native)
        self.assertIn("parse_grid_placement(", native)
        self.assertNotIn("place_layout(", native)

    def test_unclipped_top_strips(self):
        case, row = wpt.frame(SOURCE), actual()
        self.assertEqual(wpt.compare(case, row), 0)
        for i in (0, 1):
            before = actual()
            before["rects"][i][3:] = [0, 50, 90]
            self.assertEqual(wpt.compare(case, before), 500)
        clipped = [[i, i, 0, 0, 50, 90] for i in (0, 1)]
        self.assertEqual(wpt.compare(case, dict(row, rects=clipped)), 1000)
        with self.assertRaisesRegex(ValueError, "overlapping"):
            wpt.compare(case, dict(row, rects=row["rects"] * 2))

    def test_green_alone_is_not_sufficient(self):
        case = wpt.frame(SOURCE)
        for change in (dict(boxes=[]), dict(rows=[[0, 100], [100, 100]]), dict(page=100), dict(tentative=1),
                       dict(rects=actual()["rects"][::-1]), dict(overflow=190), dict(extent=190), dict(rects=None)):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(actual(), **change))
        for key, index, value in (("clips", 2, 90), ("clips", 5, 0), ("clips", 6, 0),
                                  ("boxes", 0, 0), ("rects", 0, False), ("rects", 3, -11)):
            row = actual()
            row[key][-1][index] = value
            with self.assertRaises(ValueError):
                wpt.compare(case, row)

    def test_reject_changed_layout(self):
        for old, new in (("-10px", "10px"), ("margin-top:10px", "margin-top:0px"), ("flow-root", "block"),
                         ("90px 90px", "auto auto"), ("background:green", "background:red"),
                         ("<div>" + LEAF + "</div>", LEAF)):
            with self.assertRaises(ValueError):
                wpt.frame(SOURCE.replace(old, new, 1))

    def test_cli_source_pin_and_tentative_status(self):
        page = SOURCE.encode()
        with (patch.object(wpt, "PIN", {27: sha256(page).hexdigest()}),
              patch.object(wpt.common, "check_reference") as check,
              patch.object(sys, "argv", ["probe", "--wpt-root", str(ROOT), "--fixtures", str(ROOT)])):
            for passed in (True, False):
                row = actual()
                if not passed:
                    row["rects"][0][3:] = [0, 50, 90]
                with (patch.object(Path, "read_bytes", autospec=True, return_value=page) as read,
                      patch.object(wpt.common, "native", return_value=[row]) as native,
                      redirect_stdout(StringIO()) as out):
                    self.assertEqual(wpt.main(), 0 if passed else 1)
                native.assert_called_once_with("grid_margin_break_wpt_test", "CGPUI_GRID_MARGIN_BREAK_RESULT")
                check.assert_called_with(ROOT)
                read.assert_called_once_with(ROOT / "grid-item-fragmentation-027.tentative.html")
                report = json.loads(out.getvalue())
                self.assertTrue(report["supplemental"])
                self.assertEqual(report["passed"], passed)
                [case] = report["cases"]
                self.assertTrue(case["tentative"])
                self.assertEqual(case["differing_pixels"], 0 if passed else 500)
            with patch.object(Path, "read_bytes", return_value=page + b" "), self.assertRaisesRegex(ValueError, "digest"):
                wpt.panels(ROOT, ROOT)
