"""Static block descendants: distinguish source paths, stretch fills, host paint and Grid gaps."""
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
import grid_descendant_break_wpt as wpt


def source(rows="50px 100px 50px", *, thirds=False, explicit=False, colored=False, stack=""):
    ref = "./" + wpt.REFERENCE if colored else "../../reference/ref-filled-green-100px-square.xht"
    columns = 3 if thirds or explicit else 2
    width = 150 if explicit else 100
    base = "" if explicit else "background:" + ("yellow" if colored else "red")
    under = '<div style="position:absolute;background:red;width:100px;height:100px"></div>' if explicit else ""
    gap = ";row-gap:10px" if colored else ""
    line = "grid-row:2 / 3" if explicit else "grid-row-start:2"
    extra = "<div></div>" if explicit else ""
    return f"""<link rel="match" href="{ref}">
        <div style="width:{width}px;height:100px;columns:{columns};column-gap:0;column-fill:auto;{base}">
          {under}<div style="display:grid;position:relative;grid-template-rows:{rows}{gap}">
            <div style="background:green">
              <div style="position:absolute;{line};inset:0;background:{'teal' if colored else 'green'}"></div>
              <div style="position:absolute;grid-row-start:3;inset:0;background:{'orange' if colored else 'green'}"></div>
              {extra}
            </div>{stack}
          </div>
        </div>"""


REF = """<div style="position:relative;width:100px;height:100px">
    <div style="position:absolute;width:50px;height:40px;background:green"></div>
    <div style="position:absolute;top:40px;width:50px;height:10px;background:yellow"></div>
    <div style="position:absolute;top:50px;width:50px;height:50px;background:teal"></div>
    <div style="position:absolute;left:50px;width:50px;height:60px;background:teal"></div>
    <div style="position:absolute;left:50px;top:60px;width:50px;height:40px;background:orange"></div></div>"""


class DescendantBreak(unittest.TestCase):
    def test_independent_supplement(self):
        dev = ROOT / "scripts/dev"
        for path in [dev / "grid_wpt.py", *(dev / "grid_wpt_support").glob("*.py"),
                     *(p for p in dev.glob("grid*break_wpt.py") if p.name != "grid_descendant_break_wpt.py")]:
            self.assertNotIn("grid_descendant_break_wpt", path.read_text(encoding="utf-8"))
        self.assertEqual(set(wpt.PIN), {6, 7, 12, 13, 14})
        self.assertEqual(len(set(wpt.PIN.values())), len(wpt.PIN))
        driver = Path(wpt.__file__).read_text(encoding="utf-8")
        self.assertLessEqual(len(driver.splitlines()), 140)
        self.assertIn("common.run(", driver)
        self.assertIn("common.check_reference(", driver)
        for part in ("geometry", "compare"):
            code = (dev / f"grid_wpt_support/break_descendant_{part}.py").read_text(encoding="utf-8")
            self.assertLessEqual(len(code.splitlines()), 100)
            self.assertNotIn("subprocess", code)

    def test_pinned_multicolor_reference_and_json(self):
        ref = REF.encode()
        page = source("40px 100px 40px", colored=True).encode()
        case = wpt.frame(page.decode(), wpt.reference(REF))
        with (patch.object(wpt, "PIN", {13: sha256(page).hexdigest()}),
              patch.object(wpt, "REFERENCE_SHA", sha256(ref).hexdigest()),
              patch.object(wpt.common, "check_reference") as check,
              patch.object(sys, "argv", ["probe", "--wpt-root", str(ROOT), "--fixtures", str(ROOT)])):
            for ok in (True, False):
                actual = dict(case.expected, id=13, extent=200 if ok else 250)
                with (patch.object(Path, "read_bytes", side_effect=[ref, page]),
                      patch.object(wpt.common, "native", return_value=[actual]) as native,
                      redirect_stdout(StringIO()) as output):
                    self.assertEqual(wpt.main(), 0 if ok else 1)
                check.assert_called_with(ROOT)
                native.assert_called_once_with("grid_descendant_break_wpt_test", "CGPUI_GRID_DESCENDANT_BREAK_RESULT")
                report = json.loads(output.getvalue())
                self.assertTrue(report["supplemental"])
                self.assertEqual(report["passed"], ok)
                self.assertEqual("error" in report["cases"][0], not ok)
            for data in ([ref + b" ", page], [ref, page + b" "]):
                with patch.object(Path, "read_bytes", side_effect=data), self.assertRaisesRegex(ValueError, "digest"):
                    wpt.panels(ROOT, ROOT)

    def test_overlapping_green_is_not_interchangeable(self):
        case = wpt.frame(source())
        row = dict(page=100, size=[50, 200], extent=200, overflow=200, columns=2, items=[[0, 0, 50, 50]],
                   rows=[[0, 50], [50, 100], [150, 50]], children=[[0, 1, 0, 50, 50, 150], [0, 1, 0, 150, 50, 50]],
                   clips=[[0, -1, 0, 0, 50, 50, 0, 0], [0, 0, 0, 50, 50, 50, 0, 50],
                          [0, 0, 0, 100, 50, 100, 1, 0], [0, 1, 0, 150, 50, 50, 1, 50]], fills=[],
                   rects=[[0, 0, 0, 0, 50, 50, 1], [1, 0, 0, 50, 50, 50, 1],
                          [2, 1, 0, 0, 50, 100, 1], [3, 1, 0, 50, 50, 50, 1]])
        self.assertEqual(wpt.compare(case, row), 0)
        for bad in (row["rects"][:-1], row["rects"] + row["rects"][-1:]):
            with self.assertRaisesRegex(ValueError, "ordered"):
                wpt.compare(case, dict(row, rects=bad))
        row["clips"][-1][1] = 0
        with self.assertRaisesRegex(ValueError, "clips"):
            wpt.compare(case, row)

    def test_gutter_and_overpaint_follow_actual_reference(self):
        html = source("40px 100px 40px", colored=True)
        case = wpt.frame(html, wpt.reference(REF))
        row = case.expected
        self.assertEqual(row["rows"], [[0, 40], [50, 100], [160, 40]])
        self.assertEqual(wpt.compare(case, row), 0)
        self.assertEqual(wpt.compare(case, dict(row, rects=row["rects"][:-1])), 2000)
        changed = wpt.frame(html, wpt.reference(REF.replace("yellow", "red")))
        self.assertEqual(wpt.compare(changed, row), 500)
        with self.assertRaisesRegex(ValueError, "reference"):
            wpt.frame(html)
        with self.assertRaisesRegex(ValueError, "order"):
            wpt.compare(case, dict(row, rects=row["rects"][::-1]))

    def test_continuous_bounds_do_not_include_transparent_or_opaque_extensions(self):
        stack = """<div><div style="height:20px;break-inside:avoid"></div>
                        <div style="height:50px;break-inside:avoid"></div></div>"""
        html = source("50px auto 50px", stack=stack)
        case = wpt.frame(html)
        row = case.expected
        self.assertEqual(row["size"], [50, 170])
        self.assertEqual(row["extent"], 200)
        self.assertEqual(row["children"][:2], [[0, 1, 0, 50, 50, 120], [0, 1, 0, 120, 50, 50]])
        self.assertEqual(row["fills"], [[1, 0, 70, 30, -1], [4, 1, 70, 30, 1]])
        self.assertEqual(wpt.compare(case, row), 0)
        for bad in ([], row["fills"][:1], row["fills"][1:], [[1, 0, 70, 30, -1], [5, 1, 70, 30, 1]]):
            with self.assertRaisesRegex(ValueError, "fills"):
                wpt.compare(case, dict(row, fills=bad))
        with self.assertRaisesRegex(ValueError, "block break"):
            wpt.frame(html.replace("avoid", "auto"))

    def test_subpixel_thirds_are_compared_without_rounding(self):
        case = wpt.frame(source("100px 100px 100px", thirds=True))
        row = case.expected
        self.assertEqual(row["size"], [100, 900])
        self.assertEqual(wpt.compare(case, row), 0)
        actual = [r[:] for r in row["rects"]]
        actual[0][4] = 99
        self.assertEqual(wpt.compare(case, dict(row, rects=actual)), 100)
        for bad in (99.9, True, float("nan"), 101):
            actual[0][4] = bad
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(row, rects=actual))

    def test_explicit_end_truncates_first_layer_and_leaves_third_column_blank(self):
        case = wpt.frame(source(explicit=True))
        row = case.expected
        self.assertEqual((case.host_width, row["columns"]), (150, 2))
        self.assertEqual(row["children"][0], [0, 1, 0, 50, 50, 100])
        self.assertEqual(row["children"][-1], [0, 0, 0, 0, 50, 0])
        self.assertEqual(wpt.compare(case, row), 0)
        for changes in (dict(columns=3), dict(children=row["children"][:-1]), dict(overflow=300),
                        dict(rects=row["rects"] + [[3, 2, 0, 0, 50, 100, 1]])):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(row, **changes))
