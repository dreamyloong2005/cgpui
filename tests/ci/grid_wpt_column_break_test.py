"""Column balancing, skipped fragmentainers and transparent overflow must remain distinct."""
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
import grid_column_break_wpt as wpt

GREEN = '<div style="height:100px;background:green"></div>'


def source(skip):
    if skip:
        host = "width:100px;columns:2;height:100px;column-fill:auto"
        tracks = "grid-template-rows:110px 100px"
        first = f'<div style="height:150px;contain:size">{GREEN}</div>'
    else:
        host = "position:relative;columns:1;width:50px"
        tracks = ""
        first = '<div style="break-after:column;height:100px;background:green"></div>'
    return f"""<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
        <div style="{host};column-gap:0;background:red">
          <div style="display:grid;{tracks}">{first}{GREEN}</div>
        </div>"""


def row(skip):
    first, box = (110, 150) if skip else (100, 100)
    return dict(page=100, columns=2, extent=200, overflow=200, rows=[first, 100],
                size=[50, first + 100], items=[[0, 0, 50, box], [0, first, 50, 100]],
                forced=[] if skip else [1], child=[0, 0, 50, 100] if skip else [], contained=int(skip), fills=[],
                clips=[[0, 0, 0, 50, box, 0, 0], [1, 0, first, 50, 100, 1, 0]],
                rects=[[0, 0, 0, 0, 50, 100, 1], [1, 1, 0, 0, 50, 100, 1]])


class ColumnBreak(unittest.TestCase):
    def test_independent_supplement_and_source_names(self):
        dev = ROOT / "scripts/dev"
        for path in [dev / "grid_wpt.py", *(dev / "grid_wpt_support").glob("*.py"),
                     *(p for p in dev.glob("grid*break_wpt.py") if p.name != "grid_column_break_wpt.py")]:
            self.assertNotIn("grid_column_break_wpt", path.read_text(encoding="utf-8"))
        self.assertEqual(set(wpt.PIN), {39, 0})
        self.assertEqual(len(set(wpt.PIN.values())), 2)
        self.assertLessEqual(len(Path(wpt.__file__).read_text(encoding="utf-8").splitlines()), 110)
        native = (ROOT / "tests/ui/grid_column_break_wpt_test.cpp").read_text(encoding="utf-8")
        self.assertLessEqual(len(native.splitlines()), 150)
        for call in ("balance(node.layout_grid(", "break_points(column)", "paint_grid_fragment_slice("):
            self.assertIn(call, native)
        with (patch.object(wpt.common, "source", side_effect=[source(False), source(True)]) as load,
              patch.object(wpt.common, "check_reference") as check):
            wpt.panels(ROOT, None)
        check.assert_called_once_with(ROOT)
        names = {39: "grid-item-fragmentation-039.html", 0: "grid-item-skipped-fragmentainer.html"}
        for n, call in zip(wpt.PIN, load.call_args_list, strict=True):
            self.assertEqual(call.args, ("css/css-break/grid/" + names[n], wpt.PIN[n], ROOT, None))

    def test_forced_overflow_outside_the_red_host(self):
        case, actual = wpt.frame(source(False)), row(False)
        self.assertEqual(case.backdrop, [0, 0, 50, 100, 0])
        self.assertEqual(wpt.compare(case, actual), 0)
        self.assertEqual(wpt.compare(case, dict(actual, rects=actual["rects"][:1])), 5000)
        for change in (dict(page=200), dict(columns=1), dict(forced=[]), dict(forced=[True]), dict(extent=300)):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(actual, **change))
        # Balance the two runs independently instead of summing their heights.
        unequal = wpt.frame(source(False).replace("height:100px", "height:80px", 1))
        self.assertEqual(unequal.expected["page"], 100)
        self.assertEqual(unequal.expected["size"], [50, 180])
        self.assertEqual(wpt.compare(unequal, unequal.expected), 1000)

    def test_skipped_row_keeps_its_source_and_its_own_paint(self):
        case, actual = wpt.frame(source(True)), row(True)
        self.assertEqual(case.backdrop, [0, 0, 100, 100, 0])
        self.assertEqual(wpt.compare(case, actual), 0)
        for change in (dict(extent=210), dict(overflow=300), dict(columns=3), dict(rows=[100, 100]),
                       dict(child=[]), dict(contained=0), dict(contained=True), dict(size=[50, 200]),
                       dict(clips=row(False)["clips"]), dict(rects=actual["rects"][::-1])):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(actual, **change))
        for key, i, j, value in (("rects", 1, 1, 2), ("clips", 1, 2, 100), ("clips", 0, 4, 100),
                                 ("items", 0, 3, 110), ("rects", 0, 5, 150), ("rects", 1, 0, 0)):
            bad = row(True)
            bad[key][i][j] = value
            with self.assertRaises(ValueError):
                wpt.compare(case, bad)

    def test_fail_closed_on_changed_hosts_or_boundaries(self):
        for bad in (source(False).replace("break-after:column", "break-after:page"),
                    source(False).replace("columns:1", "columns:2"), source(True).replace("110px", "100px"),
                    source(True).replace("contain:size", "contain:paint"), source(True).replace("auto", "balance"),
                    source(True).replace("background:green", "background:red", 1)):
            with self.assertRaises(ValueError):
                wpt.frame(bad)

    def test_cli_and_source_pin(self):
        page = source(True).encode()
        with (patch.object(wpt, "PIN", {0: sha256(page).hexdigest()}),
              patch.object(wpt.common, "check_reference"),
              patch.object(sys, "argv", ["probe", "--wpt-root", str(ROOT), "--fixtures", str(ROOT)])):
            for passed in (True, False):
                actual = dict(row(True), id=0, columns=2 if passed else 3)
                with (patch.object(Path, "read_bytes", return_value=page),
                      patch.object(wpt.common, "native", return_value=[actual]) as native,
                      redirect_stdout(StringIO()) as out):
                    self.assertEqual(wpt.main(), 0 if passed else 1)
                native.assert_called_once_with("grid_column_break_wpt_test", "CGPUI_GRID_COLUMN_BREAK_RESULT")
                report = json.loads(out.getvalue())
                self.assertTrue(report["supplemental"])
                self.assertEqual(report["passed"], passed)
                self.assertEqual("error" in report["cases"][0], not passed)
            with patch.object(Path, "read_bytes", return_value=page + b" "), self.assertRaisesRegex(ValueError, "digest"):
                wpt.panels(ROOT, ROOT)
