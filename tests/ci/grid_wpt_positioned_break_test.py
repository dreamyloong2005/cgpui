"""Check static position, row growth and the ordered ink of positioned Grid fragments."""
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
import grid_positioned_break_wpt as wpt


def source(grid, items, *, columns=2, outside=False, wrapper=False):
    host = "position:relative" if outside else "background:red"
    if not outside and not wrapper:
        grid += ";position:relative"
    body = f'<div style="display:grid;{grid}">{items}</div>'
    if wrapper:
        body = f'<div style="position:relative">{body}</div>'
    return f"""<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
        <div style="width:100px;height:100px;columns:{columns};column-gap:0;column-fill:auto;{host}">
          {body}
        </div>"""


def absolute(height, style="", width=50, children=""):
    return f'<div style="position:absolute;width:{width}px;height:{height}px;background:green;{style}">{children}</div>'


def solid(color, children=""):
    return f'<div style="width:25px;height:100px;background:{color}">{children}</div>'


def halves(color):
    return f'<div style="height:50px;width:25px"></div><div style="height:50px;width:25px;background:{color}"></div>'


class PositionedBreak(unittest.TestCase):
    def test_independent_supplement(self):
        dev = ROOT / "scripts/dev"
        for path in [dev / "grid_wpt.py", *(dev / "grid_wpt_support").glob("*.py"),
                     *(p for p in dev.glob("grid*break_wpt.py") if p.name != "grid_positioned_break_wpt.py")]:
            self.assertNotIn("grid_positioned_break_wpt", path.read_text(encoding="utf-8"))
        self.assertEqual(set(wpt.PIN), {1, 2, 3, 4, 5, 8, 9, 10, 11})
        self.assertEqual(len(set(wpt.PIN.values())), len(wpt.PIN))
        driver = Path(wpt.__file__).read_text(encoding="utf-8")
        self.assertLessEqual(len(driver.splitlines()), 130)
        self.assertIn("common.run(", driver)
        self.assertIn("common.check_reference(", driver)
        for stem, limit in (("geometry", 135), ("compare", 65)):
            helper = (dev / f"grid_wpt_support/break_positioned_{stem}.py").read_text(encoding="utf-8")
            self.assertLessEqual(len(helper.splitlines()), limit)
            self.assertNotIn("subprocess", helper)

    def test_in_flow_wrapper_digest_and_json(self):
        page = source("height:200px", absolute(200), wrapper=True).encode()
        actual = dict(id=1, size=[50, 200], rows=[], columns=2, extent=200, overflow=200,
                      items=[[1, 0, 0, 50, 200, 0, 0, 50, 200]], forced=[], fills=[], children=[],
                      clips=[[0, 0, i * 100, 50, 100, i, 0] for i in (0, 1)],
                      rects=[[0, i, 0, 0, 50, 100, 1] for i in (0, 1)])
        with (patch.object(wpt, "PIN", {1: sha256(page).hexdigest()}),
              patch.object(wpt.common, "check_reference") as ref,
              patch.object(sys, "argv", ["probe", "--wpt-root", str(ROOT), "--fixtures", str(ROOT)])):
            for ok in (True, False):
                row = dict(actual, clips=actual["clips"] if ok else [])
                with (patch.object(Path, "read_bytes", return_value=page),
                      patch.object(wpt.common, "native", return_value=[row]) as native,
                      redirect_stdout(StringIO()) as output):
                    self.assertEqual(wpt.main(), 0 if ok else 1)
                ref.assert_called_with(ROOT)
                native.assert_called_once_with("grid_positioned_break_wpt_test", "CGPUI_GRID_POSITIONED_BREAK_RESULT")
                report = json.loads(output.getvalue())
                self.assertTrue(report["supplemental"])
                self.assertEqual(report["passed"], ok)
                self.assertEqual("error" in report["cases"][0], not ok)
            with patch.object(Path, "read_bytes", return_value=page + b" "), self.assertRaisesRegex(ValueError, "digest"):
                wpt.panels(ROOT, ROOT)

    def test_empty_tracks_and_parallel_alignment(self):
        span = "grid-row-start:1;grid-row-end:3;align-self:"
        first = absolute(150, span + "center") + absolute(25, span + "end") + absolute(25, span + "start")
        case = wpt.frame(source("height:200px;grid-template-rows:50px 150px", first))
        self.assertEqual(case["rows"], [50, 150])
        self.assertEqual(case["clips"], [[0, 0, 25, 50, 75, 0, 25], [0, 0, 100, 50, 75, 1, 0],
                                         [1, 0, 175, 50, 25, 1, 75], [2, 0, 0, 50, 25, 0, 0]])
        self.assertEqual(wpt.compare(case, case), 0)
        self.assertEqual(wpt.compare(case, dict(case, rects=case["rects"][1:])), 3750)
        with self.assertRaisesRegex(ValueError, "ordered"):
            wpt.compare(case, dict(case, rects=case["rects"] * 2))

    def test_forced_row_moves_only_its_item(self):
        html = source("height:200px;grid-template-rows:50px 100px",
                      absolute(100) + '<div style="height:50px;grid-row-start:2;break-before:column;background:green"></div>'
                      + absolute(50, "grid-row-start:2;align-self:end"))
        case = wpt.frame(html)
        self.assertEqual(case["forced"], [1])
        self.assertEqual(case["clips"], [[1, 0, 50, 50, 50, 1, 0], [0, 0, 0, 50, 100, 0, 0],
                                         [2, 0, 150, 50, 50, 1, 50]])
        for changes in (dict(columns=3), dict(extent=250), dict(forced=[]), dict(forced=[True])):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(case, **changes))
        with self.assertRaises(ValueError):
            wpt.frame(html.replace("break-before:column", "break-before:page"))

    def test_stack_growth_preserves_continuous_sources_and_updates_bottom(self):
        stack = '<div style="break-inside:avoid;height:40px"></div>' * 2
        html = source("grid-template-rows:50px auto", absolute(100) + f'<div style="grid-row-start:2">{stack}</div>'
                      + absolute(40, "grid-row-start:2;align-self:end") + absolute(60, "bottom:-60px"))
        actual = dict(columns=2, extent=140, overflow=200, size=[50, 130], rows=[50, 80], forced=[],
                      items=[[1, 0, 0, 50, 100], [0, 0, 50, 50, 80], [1, 0, 90, 50, 40], [1, 0, 130, 50, 60]],
                      children=[[1, 0, 50, 50, 40], [1, 0, 90, 50, 40]], fills=[[0, 0, 90, 10]],
                      clips=[[1, 0, 50, 50, 40, 0, 50], [1, 0, 90, 50, 40, 1, 0], [0, 0, 0, 50, 100, 0, 0],
                             [2, 0, 90, 50, 40, 1, 0], [3, 0, 130, 50, 60, 1, 40]],
                      rects=[[0, 0, 0, 0, 50, 100, 1], [2, 1, 0, 0, 50, 40, 1], [3, 1, 0, 40, 50, 60, 1]])
        case = wpt.frame(html)
        self.assertEqual(wpt.compare(case, actual), 0)
        for changes in (dict(fills=[]), dict(overflow=140), dict(rows=[50, 90]), dict(children=[])):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(actual, **changes))
        self.assertEqual(wpt.frame(html.replace("bottom:-60px", "bottom:-55px"))["clips"][-1][-1], 35)

    def test_unfragmented_static_box_and_white_surround(self):
        overlay = absolute(100, width=25, children=halves("white"))
        flow = solid("green") + solid("green", halves("red")) + solid("green") * 2
        case = wpt.frame(source("height:400px;align-items:center", overlay + flow, columns=4, outside=True))
        self.assertEqual(case["clips"][-1], [0, 0, 150, 25, 100, 1, 50])
        self.assertEqual(case["rects"][-2:], [[0, 1, 0, 50, 25, 100, 1], [0, 1, 0, 100, 25, 50, 2]])
        self.assertEqual(wpt.compare(case, case), 0)
        self.assertEqual(wpt.compare(case, dict(case, rects=case["rects"][:-1])), 1250)
        with self.assertRaisesRegex(ValueError, "ordered"):
            wpt.compare(case, dict(case, rects=case["rects"][0:2] + case["rects"][3:]))
        for bad in (0.01, False, -1, float("nan")):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(case, rects=[[0, 1, bad, 50, 25, 100, 1]]))

    def test_positioned_paint_must_follow_in_flow_ink(self):
        html = source("height:200px", absolute(100, width=100)
                      + '<div style="width:50px;height:200px;background:red"></div>', outside=True)
        case = wpt.frame(html)
        self.assertEqual(case["items"][0], [1, 0, 0, 100, 100, 0, 0, 100, 100])
        self.assertEqual(wpt.compare(case, case), 0)
        self.assertEqual(wpt.compare(case, dict(case, rects=case["rects"][::-1])), 10000)
        with self.assertRaisesRegex(ValueError, "ordered"):
            wpt.compare(case, dict(case, rects=case["rects"][-1:]))
