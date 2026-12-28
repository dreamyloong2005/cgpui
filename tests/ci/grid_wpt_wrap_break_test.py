"""Preserve line ownership, half-pixel clips and separate background extensions."""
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
import grid_wrap_break_wpt as wpt


def source(peer=False):
    def stack(width, *heights):
        boxes = "".join(f'<div style="display:inline-block;width:{width}px;height:{h}px"></div>' for h in heights)
        return f'<div style="background:green;line-height:0">{boxes}</div>'

    if peer:
        host, cell = "", "grid-column:1 / span 2"
        grid = "grid-template-columns:12.5px 12.5px;grid-template-rows:auto 140px"
        items = '<div style="background:green"></div>' + stack(12.5, 60, 60, 60)
    else:
        host, cell = "orphans:1", ""
        grid = "grid-template-rows:auto auto 170px"
        items = stack(25, 80, 30) + stack(25, 60, 30)
    return f"""<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
        <div style="width:100px;height:100px;columns:4;column-gap:0;background:red;{host}">
          <div style="display:grid;{grid}">{items}<div style="background:green;{cell}"></div></div>
        </div>"""


def successive():
    return dict(columns=4, extent=400, overflow=400, orphans=1, widows=2, tracks=[25], rows=[110, 90, 170],
                items=[[0, 0, 25, 110], [0, 110, 25, 90], [0, 200, 25, 170]],
                lines=[[0, 0, 0, 25, 80], [0, 0, 80, 25, 30], [1, 0, 110, 25, 60], [1, 0, 170, 25, 30]],
                rects=[[0, 0, 0, 0, 0, 25, 80], [0, 80, 1, 0, 0, 25, 30], [1, 110, 1, 0, 30, 25, 60],
                       [1, 170, 2, 0, 0, 25, 30], [2, 200, 2, 0, 30, 25, 70], [2, 270, 3, 0, 0, 25, 100]],
                fills=[[0, 0, 0, 0, 80, 25, 20], [1, 110, 1, 0, 90, 25, 10]])


def parallel():
    return dict(columns=4, extent=400, overflow=400, orphans=2, widows=2, tracks=[12.5, 12.5], rows=[180, 140],
                items=[[0, 0, 12.5, 180], [12.5, 0, 12.5, 180], [0, 180, 25, 140]],
                lines=[[1, 12.5, y, 12.5, 60] for y in (0, 60, 120)],
                rects=[[0, 0, 0, 0, 0, 12.5, 100], [0, 100, 1, 0, 0, 12.5, 80],
                       [1, 0, 0, 12.5, 0, 12.5, 60], [1, 60, 1, 12.5, 0, 12.5, 60],
                       [1, 120, 2, 12.5, 0, 12.5, 60], [2, 180, 2, 0, 60, 25, 40], [2, 220, 3, 0, 0, 25, 100]],
                fills=[[0, 100, 1, 0, 80, 12.5, 20], [0, 100, 2, 0, 0, 12.5, 60],
                       [1, 0, 0, 12.5, 60, 12.5, 40], [1, 60, 1, 12.5, 60, 12.5, 40]])


class WrapBreak(unittest.TestCase):
    def test_independent_supplement(self):
        dev = ROOT / "scripts/dev"
        for path in [dev / "grid_wpt.py", *(dev / "grid_wpt_support").glob("*.py"),
                     *(p for p in dev.glob("grid*break_wpt.py") if p.name != "grid_wrap_break_wpt.py")]:
            self.assertNotIn("grid_wrap_break_wpt", path.read_text(encoding="utf-8"))
        self.assertEqual(set(wpt.PIN), {20, 22})
        code = Path(wpt.__file__).read_text(encoding="utf-8")
        self.assertLessEqual(len(code.splitlines()), 150)
        self.assertIn("common.run(", code)
        self.assertIn("common.check_reference(", code)
        helper = (dev / "grid_wpt_support/break_wrap_compare.py").read_text(encoding="utf-8")
        self.assertLessEqual(len(helper.splitlines()), 80)
        self.assertNotIn("subprocess", helper)

    def test_successive_rows_keep_their_continuous_sources(self):
        case = wpt.frame(source())
        row = successive()
        self.assertEqual(wpt.compare(case, row), 0)
        for change in (dict(orphans=2), dict(orphans=True), dict(widows=1), dict(extent=470),
                       dict(rows=[130, 100, 170]), dict(lines=[]), dict(overflow=500)):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(row, **change))
        row["rects"][4][1] = 230
        with self.assertRaisesRegex(ValueError, "owners"):
            wpt.compare(case, row)

    def test_exact_half_pixel_geometry(self):
        case = wpt.frame(source(True))
        row = parallel()
        self.assertEqual(wpt.compare(case, row), 0)
        for bad in (12.25, 12.49999999, 12.50000001, True, float("nan")):
            row["rects"][0][5] = bad
            with self.assertRaisesRegex(ValueError, "half-pixel"):
                wpt.compare(case, row)
        row["rects"][0][5] = 12
        self.assertEqual(wpt.compare(case, row), 100)
        row["rects"][0][5] = 13
        with self.assertRaisesRegex(ValueError, "overlap"):
            wpt.compare(case, row)

    def test_extensions_belong_to_the_stretched_peer(self):
        case = wpt.frame(source(True))
        row = parallel()
        self.assertEqual(wpt.compare(case, dict(row, fills=row["fills"][1:])), 260)
        with self.assertRaisesRegex(ValueError, "rects"):
            wpt.compare(case, dict(row, rects=row["rects"] + row["fills"], fills=[]))
        row["fills"][1][0] = 1
        with self.assertRaisesRegex(ValueError, "fills"):
            wpt.compare(case, row)

    def test_reject_unsupported_geometry(self):
        for bad in (source().replace("orphans:1", "orphans:2"), source().replace("inline-block", "block"),
                    source().replace("60px", "90px"), source().replace("170px", "70px"),
                    source(True).replace("span 2", "span 1"), source(True).replace("12.5px", "12.4px")):
            with self.assertRaises(ValueError):
                wpt.frame(bad)

    def test_cli_and_pinned_source(self):
        page = source(True).encode()
        with (patch.object(wpt, "PIN", {22: sha256(page).hexdigest()}),
              patch.object(wpt.common, "check_reference") as check,
              patch.object(sys, "argv", ["probe", "--wpt-root", str(ROOT), "--fixtures", str(ROOT)])):
            for passed in (True, False):
                with (patch.object(Path, "read_bytes", return_value=page),
                      patch.object(wpt.common, "native", return_value=[
                          dict(parallel(), id=22, tracks=[12.5, 12.5] if passed else [12, 13])]) as native,
                      redirect_stdout(StringIO()) as out):
                    self.assertEqual(wpt.main(), 0 if passed else 1)
                native.assert_called_once_with("grid_wrap_break_wpt_test", "CGPUI_GRID_WRAP_BREAK_RESULT")
                check.assert_called_with(ROOT)
                report = json.loads(out.getvalue())
                self.assertTrue(report["supplemental"])
                self.assertEqual(report["passed"], passed)
                self.assertEqual("error" in report["cases"][0], not passed)
            with patch.object(Path, "read_bytes", return_value=page + b" "), self.assertRaisesRegex(ValueError, "digest"):
                wpt.panels(ROOT, ROOT)
