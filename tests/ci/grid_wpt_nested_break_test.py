"""Check real grid decoration growth and the hidden final break in overflow."""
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
import grid_nested_break_wpt as wpt


def source(nested):
    if nested:
        host = "column-gap:0"
        content = """<div style="display:grid;background:green">
          <div style="display:grid"><div style="line-height:0">
            <div style="display:inline-block;width:50px;height:50px"></div>
            <div style="display:inline-block;width:50px;height:100px"></div>
          </div></div></div>"""
    else:
        host = "gap:0;position:relative"
        content = """<div style="display:grid">
          <div style="height:50px;background:green"></div>
          <div><div style="height:100px;background:green;break-inside:avoid"></div></div>
          <div style="width:0;height:50px;break-inside:avoid"></div></div>
          <div style="position:absolute;left:0;bottom:0;width:50px;height:50px;background:green"></div>"""
    return f"""<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
        <div style="width:100px;height:100px;columns:2;background:red;{host}">{content}</div>"""


def nested():
    return dict(columns=2, extent=200, overflow=200, rows=[150],
                boxes=[[0, 0, 0, 50, 150], [1, 0, 0, 50, 150], [2, 0, 0, 50, 150],
                       [3, 0, 0, 50, 50], [3, 0, 50, 50, 100]],
                clips=[[0, 0, 0, 0, 50, 50, 0, 0], [0, 0, 0, 50, 50, 100, 1, 0]], fills=[[0, 0, 50, 50]],
                rects=[[-1, 0, 0, 0, 50, 100], [-1, 1, 0, 0, 50, 100]])


def avoid():
    return dict(columns=3, extent=250, overflow=250, rows=[50, 100, 50],
                boxes=[[0, 0, 0, 50, 200], [1, 0, 0, 50, 50], [1, 0, 50, 50, 100],
                       [2, 0, 50, 50, 100], [1, 0, 150, 0, 50]],
                clips=[[0, -1, 0, 0, 50, 50, 0, 0], [1, -1, 0, 50, 50, 100, 1, 0],
                       [2, -1, 0, 150, 0, 50, 2, 0]], fills=[],
                rects=[[0, 0, 0, 0, 50, 50], [1, 1, 0, 0, 50, 100]])


class NestedBreak(unittest.TestCase):
    def test_independent_supplement(self):
        dev = ROOT / "scripts/dev"
        for path in [dev / "grid_wpt.py", *(dev / "grid_wpt_support").glob("*.py"),
                     *(p for p in dev.glob("grid*break_wpt.py") if p.name != "grid_nested_break_wpt.py")]:
            self.assertNotIn("grid_nested_break_wpt", path.read_text(encoding="utf-8"))
        self.assertEqual(set(wpt.PIN), {18, 43})
        self.assertTrue(set(wpt.PIN).isdisjoint(wpt.common.PIN))
        code = Path(wpt.__file__).read_text(encoding="utf-8")
        self.assertLessEqual(len(code.splitlines()), 140)
        for shared in ("common.check_reference(", "common.source(", "common.compare(", "common.run("):
            self.assertIn(shared, code)
        native = (ROOT / "tests/ui/grid_nested_break_wpt_test.cpp").read_text(encoding="utf-8")
        self.assertLessEqual(len(native.splitlines()), 140)
        self.assertIn("paint_grid_fragment_slice(", native)
        self.assertIn("paint_grid_fragment_background(", native)
        self.assertNotIn("place_layout(", native)

    def test_root_decoration_grows_not_continuous_box(self):
        case, row = wpt.frame(source(True)), nested()
        self.assertEqual(wpt.compare(case, row), 0)
        for change in (dict(extent=150), dict(rows=[200]), dict(fills=[]), dict(rects=None),
                       dict(rects=row["rects"] * 2), dict(rects=row["rects"][::-1])):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(row, **change))
        row["rects"][1][-1] = 50
        self.assertEqual(wpt.compare(case, row), 2500)
        row = nested()
        row["rects"][0][0] = 0
        with self.assertRaisesRegex(ValueError, "owner"):
            wpt.compare(case, row)

    def test_transparent_overflow_must_still_fragment(self):
        case, row = wpt.frame(source(False)), avoid()
        self.assertEqual(wpt.compare(case, row), 0)
        self.assertEqual(wpt.compare(case, dict(row, rects=row["rects"][:1])), 5000)
        for change in (dict(columns=2), dict(overflow=200), dict(clips=row["clips"][:-1]),
                       dict(boxes=row["boxes"][:-1]), dict(rects=row["rects"] + [[2, 2, 0, 0, 1, 50]])):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(row, **change))
        for bad in (1, 2.01, True):
            row["clips"][-1][-2] = bad
            with self.assertRaisesRegex(ValueError, "clips"):
                wpt.compare(case, row)

    def test_reject_changed_host_and_children(self):
        for bad in (source(True).replace("inline-block", "block"), source(True).replace("column-gap:0", "gap:2px"),
                    source(False).replace("width:0", "width:1px"), source(False).replace("avoid", "auto"),
                    source(False).replace("background:green", "background:red")):
            with self.assertRaises(ValueError):
                wpt.frame(bad)

    def test_cli_and_pins(self):
        page = source(False).encode()
        with (patch.object(wpt, "PIN", {43: sha256(page).hexdigest()}),
              patch.object(wpt.common, "check_reference") as check,
              patch.object(sys, "argv", ["probe", "--wpt-root", str(ROOT), "--fixtures", str(ROOT)])):
            for passed in (True, False):
                actual = dict(avoid(), id=43, columns=3 if passed else 2)
                with (patch.object(Path, "read_bytes", return_value=page),
                      patch.object(wpt.common, "native", return_value=[actual]) as native,
                      redirect_stdout(StringIO()) as out):
                    self.assertEqual(wpt.main(), 0 if passed else 1)
                native.assert_called_once_with("grid_nested_break_wpt_test", "CGPUI_GRID_NESTED_BREAK_RESULT")
                check.assert_called_with(ROOT)
                report = json.loads(out.getvalue())
                self.assertTrue(report["supplemental"])
                self.assertEqual(report["passed"], passed)
                self.assertEqual("error" in report["cases"][0], not passed)
            with patch.object(Path, "read_bytes", return_value=page + b" "), self.assertRaisesRegex(ValueError, "digest"):
                wpt.panels(ROOT, ROOT)
