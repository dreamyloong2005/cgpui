"""Check equal line resolution independently of the grid-item-oof fixtures."""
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
import grid_coincident_break_wpt as wpt


def source(a=None, b=None):
    stack = "" if a is None else "".join(
        f'<div style="height:{h}px;break-inside:avoid"></div>' for h in (a, b))
    first = "auto" if stack else "100px"
    last = 100 - (b or 0)
    return f"""<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
        <div style="width:100px;height:100px;columns:2;gap:0;column-fill:auto">
          <div style="display:grid;position:relative;grid-template:{first} {last}px / auto;background:red">
            <div style="background:green">{stack}</div>
            <div style="position:absolute;top:0;left:0;width:50px;height:{last}px;
                        grid-row-start:2;grid-row-end:2;background:green"></div>
          </div>
        </div>"""


class CoincidentBreak(unittest.TestCase):
    def test_standalone_and_distinct_from_oof(self):
        dev = ROOT / "scripts/dev"
        for path in [dev / "grid_wpt.py", *(dev / "grid_wpt_support").glob("*.py"),
                     *(p for p in dev.glob("grid*break_wpt.py") if p.name != "grid_coincident_break_wpt.py")]:
            self.assertNotIn("grid_coincident_break_wpt", path.read_text(encoding="utf-8"))
        self.assertEqual(set(wpt.PIN), {8, 9})
        self.assertEqual(len(set(wpt.PIN.values())), 2)
        self.assertLessEqual(len(Path(wpt.__file__).read_text(encoding="utf-8").splitlines()), 105)
        with (patch.object(wpt.common, "check_reference") as reference,
              patch.object(wpt.common, "source", side_effect=[source(), source(70, 70)]) as load):
            wpt.panels(ROOT, None)
        reference.assert_called_once_with(ROOT)
        for n, call in zip((8, 9), load.call_args_list, strict=True):
            self.assertEqual(call.args, (f"css/css-break/grid/grid-item-00{n}.html", wpt.PIN[n], ROOT, None))

    def test_cli_validates_source_hash_and_paint(self):
        page = source().encode()
        case = wpt.frame(page.decode())
        with (patch.object(wpt, "PIN", {8: sha256(page).hexdigest()}),
              patch.object(wpt.common, "check_reference"),
              patch.object(sys, "argv", ["probe", "--wpt-root", str(ROOT), "--fixtures", str(ROOT)])):
            for ok in (True, False):
                row = dict(case.expected, id=8, rects=case.expected["rects"] if ok else [])
                with (patch.object(Path, "read_bytes", return_value=page),
                      patch.object(wpt.common, "native", return_value=[row]) as native,
                      redirect_stdout(StringIO()) as output):
                    self.assertEqual(wpt.main(), 0 if ok else 1)
                native.assert_called_once_with("grid_coincident_break_wpt_test", "CGPUI_GRID_COINCIDENT_BREAK_RESULT")
                report = json.loads(output.getvalue())
                self.assertTrue(report["supplemental"])
                self.assertEqual(report["passed"], ok)
                self.assertEqual(report["cases"][0]["differing_pixels"], 0 if ok else 10000)
            with patch.object(Path, "read_bytes", return_value=page + b" "), self.assertRaisesRegex(ValueError, "digest"):
                wpt.panels(ROOT, ROOT)

    def test_equal_lines_keep_start_and_do_not_create_an_implicit_track(self):
        case = wpt.frame(source())
        row = case.expected
        self.assertEqual(row["rows"], [[0, 100], [100, 100]])
        self.assertEqual(row["clips"], [[0, -1, 0, 0, 50, 100, 0, 0], [1, -1, 0, 100, 50, 100, 1, 0]])
        self.assertEqual(wpt.compare(case, row), 0)
        self.assertEqual(wpt.compare(case, dict(row, rects=row["rects"][:-1])), 5000)
        for change in (dict(columns=3), dict(rows=row["rows"] + [[200, 0]]), dict(background=False),
                       dict(rects=row["rects"] + [row["rects"][-1]]), dict(rects=row["rects"][::-1])):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(row, **change))

    def test_growth_changes_destination_only(self):
        case = wpt.frame(source(70, 70))
        row = dict(page=100, columns=2, extent=200, overflow=200, size=[50, 170], background=0,
                   rows=[[0, 140], [140, 30]], items=[[0, 0, 0, 50, 140], [1, 0, 140, 50, 30]],
                   children=[[0, 0, 50, 70], [0, 70, 50, 70]], fills=[[0, 0, 70, 30, 1]],
                   clips=[[0, -1, 0, 0, 50, 70, 0, 0], [0, -1, 0, 70, 50, 70, 1, 0],
                          [1, -1, 0, 140, 50, 30, 1, 70]],
                   rects=[[0, 0, 0, 0, 50, 70, 1], [1, 1, 0, 0, 50, 70, 1], [2, 1, 0, 70, 50, 30, 1]])
        self.assertEqual(wpt.compare(case, row), 0)
        self.assertEqual(wpt.compare(case, dict(row, rects=row["rects"][:-1])), 1500)
        for bad in (dict(fills=[]), dict(fills=[[1, 0, 70, 30, 1]]), dict(fills=[[0, 0, 70, 30, 0]]),
                    dict(extent=170), dict(overflow=170), dict(size=[50, 200]), dict(children=[])):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(row, **bad))
        for index, value in ((3, 170), (7, 40), (7, 70.01)):
            clips = [part[:] for part in row["clips"]]
            clips[-1][index] = value
            with self.assertRaisesRegex(ValueError, "clips"):
                wpt.compare(case, dict(row, clips=clips))
        other = wpt.frame(source(60, 65)).expected
        self.assertEqual(other["fills"], [[0, 0, 60, 40, 1]])
        self.assertEqual(other["clips"][-1], [1, -1, 0, 125, 50, 35, 1, 65])

    def test_unsupported_styles_and_breaks_fail_closed(self):
        html = source(70, 70)
        for before, after in (("gap:0", "gap:1px"), ("grid-row-start:2", "grid-row-start:1"),
                              ("grid-row-end:2", "grid-row-end:auto"), ("left:0", "right:0"),
                              ("break-inside:avoid", "break-inside:auto"), (" / auto", " / auto auto"),
                              ("background:red", "background:green"), ("match", "mismatch")):
            with self.assertRaises(ValueError):
                wpt.frame(html.replace(before, after))
        with self.assertRaises(ValueError):
            wpt.frame(source(40, 60))
