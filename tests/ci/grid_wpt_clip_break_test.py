"""Native source clips and ordered paint are distinct from host clipping."""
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
import grid_clip_break_wpt as wpt

REF = '<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">'
GAP = REF + """
  <div style="columns:5;width:180px;height:100px;column-gap:20px;column-rule:20px solid green">
    <div style="display:grid;overflow:clip;max-height:300px">
      <div style="height:300px;background:green"></div>
      <div style="height:200px;background:red"></div>
      <div style="height:10px;background:red;break-before:column"></div>
    </div>
  </div>"""
ONLY = f'<link rel="match" href="../../reference/{wpt.SQUARE}">' + """
  <style>.content { contain:size; width:50px; background:green; }</style>
  <div style="columns:2;width:100px;height:100px;column-gap:0px;position:relative">
    <div style="display:grid;overflow:clip;max-height:200px">
      <div class="content" style="height:50px"></div><div class="content" style="height:150px"></div>
    </div>
    <div class="content" style="position:absolute;left:0px;top:50px;height:50px"></div>
  </div>"""


def row(columns, height, overflow, rows, items, clips, rects, *, forced=None, width=50, extent=None):
    return dict(columns=columns, size=[width, height], extent=extent or height, overflow=overflow,
                rows=rows, items=items, clips=clips, rects=rects, forced=forced or [])


class ClipBreak(unittest.TestCase):
    def test_independent_supplement(self):
        dev = ROOT / "scripts/dev"
        for path in [dev / "grid_wpt.py", *(dev / "grid_wpt_support").glob("*.py"),
                     *[p for p in dev.glob("grid*break_wpt.py") if p.name != "grid_clip_break_wpt.py"]]:
            self.assertNotIn("grid_clip_break_wpt", path.read_text(encoding="utf-8"))
        self.assertEqual(set(wpt.PIN), {6, 8, 9, 12, 13})
        code = Path(wpt.__file__).read_text(encoding="utf-8")
        self.assertLessEqual(len(code.splitlines()), 150)
        self.assertIn("common.run(", code)
        self.assertIn("common.check_reference(", code)
        helper = (dev / "grid_wpt_support/break_clip_geometry.py").read_text(encoding="utf-8")
        self.assertLessEqual(len(helper.splitlines()), 135)
        self.assertNotIn("subprocess", helper)

    def test_inline_clip_keeps_four_columns_and_paint_order(self):
        case = wpt.frame(REF + """
          <div style="columns:4;width:100px;height:100px;column-gap:0;background:red">
            <div style="display:grid;overflow-x:clip;height:200px">
              <div style="width:100px;background:red">
                <div style="width:25px;height:400px;background:green"></div>
              </div>
            </div>
          </div>""")
        rects = [[i, 0, 0, 25, 100, c] for i in range(4) for c in (0, 1)]
        actual = row(4, 200, 400, [400], [[0, 0, 100, 400]],
                     [[0, 0, i*100, 25, 100, i, 0] for i in range(4)], rects, width=25)
        self.assertEqual(wpt.compare(case, actual), 0)
        self.assertEqual(wpt.compare(case, dict(actual, rects=rects[:-1])), 2500)
        self.assertEqual(wpt.compare(case, dict(actual, rects=rects[::-1])), 10000)
        with self.assertRaisesRegex(ValueError, "ordered"):
            wpt.compare(case, dict(actual, rects=rects[1::2]))
        with self.assertRaisesRegex(ValueError, "outside"):
            wpt.compare(case, dict(actual, rects=rects + [[3, 0, 0, 100, 100, 0]]))

    def test_no_empty_column_or_rule_past_clipped_edge(self):
        case = wpt.frame(GAP)
        actual = row(3, 300, 300, [300, 200, 10], [[0, 0, 20, 300], [0, 300, 20, 200], [0, 500, 20, 10]],
                     [[0, 0, i*100, 20, 100, i, 0] for i in range(3)],
                     [[i, 0, 0, 20, 100, 1] for i in range(3)], forced=[2], width=20)
        self.assertEqual(wpt.compare(case, actual), 0)
        for bad in (dict(columns=4), dict(overflow=510), dict(rows=[300]), dict(forced=[]), dict(forced=[True]),
                    dict(clips=actual["clips"][:-1]), dict(rects=actual["rects"] + [[3, 0, 0, 20, 10, 0]])):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(actual, **bad))
        with self.assertRaisesRegex(ValueError, "geometry"):
            wpt.frame(GAP.replace("solid green", "solid red"))

    def test_size_containment_leaves_room_for_overlay(self):
        case = wpt.frame(ONLY)
        actual = row(2, 200, 200, [50, 150], [[0, 0, 50, 50], [0, 50, 50, 150]],
                     [[0, 0, 0, 50, 50, 0, 0], [1, 0, 50, 50, 100, 1, 0]],
                     [[0, 0, 0, 50, 50, 1], [1, 0, 0, 50, 100, 1]])
        self.assertEqual(wpt.compare(case, actual), 0)
        with self.assertRaisesRegex(ValueError, "ordered"):
            wpt.compare(case, dict(actual, rects=[[i, 0, 0, 50, 100, 1] for i in range(2)]))
        with self.assertRaisesRegex(ValueError, "clips"):
            wpt.compare(wpt.frame(ONLY.replace('class="content" style="height:150px"',
                                               'style="height:150px;background:green"')), actual)

    def test_wide_item_paints_over_neighbor_column(self):
        case = wpt.frame(REF + """
          <div style="width:100px;height:100px;background:red"><div style="columns:2;height:110px;gap:0">
            <div style="contain:size;height:50px;background:green"></div>
            <div style="display:grid">
              <div style="contain:size;height:50px;background:green;width:200%"></div>
              <div style="contain:size;height:50px;background:green"></div>
            </div>
          </div></div>""")
        actual = row(2, 100, 110, [50, 50], [[0, 0, 100, 50], [0, 50, 50, 50]],
                     [[0, 0, 0, 100, 50, 0, 50], [1, 0, 50, 50, 50, 1, 0]],
                     [[0, 0, 0, 50, 50, 1], [0, 0, 50, 100, 50, 1], [1, 0, 0, 50, 50, 1]], extent=110)
        self.assertEqual(wpt.compare(case, actual), 0)
        actual["rects"][1][3] = 50
        self.assertEqual(wpt.compare(case, actual), 2500)

    def test_centered_overflow_is_clipped_by_the_host_only(self):
        case = wpt.frame(REF + """
          <div style="columns:2;width:100px;height:100px;column-gap:0;overflow:hidden;background:red">
            <div style="display:grid;height:200px;align-content:center">
              <div style="height:300px;background:green"></div>
            </div>
          </div>""")
        actual = row(3, 200, 250, [300], [[0, -50, 50, 300]],
                     [[0, 0, -50, 50, 150, 0, -50], [0, 0, 100, 50, 100, 1, 0], [0, 0, 200, 50, 50, 2, 0]],
                     [[0, 0, -50, 50, 150, 1], [1, 0, 0, 50, 100, 1], [2, 0, 0, 50, 50, 1]])
        self.assertEqual(wpt.compare(case, actual), 0)
        with self.assertRaisesRegex(ValueError, "ordered"):
            wpt.compare(case, dict(actual, rects=actual["rects"][:-1]))

    def test_pinned_reference_and_json(self):
        ref = b'<div style="background:green;width:100px;height:100px"></div>'
        page = ONLY.encode()
        with (patch.object(wpt, "PIN", {9: sha256(page).hexdigest()}),
              patch.object(wpt, "SQUARE_SHA", sha256(ref).hexdigest()),
              patch.object(wpt.common, "check_reference") as check,
              patch.object(sys, "argv", ["probe", "--wpt-root", str(ROOT), "--fixtures", str(ROOT)])):
            for passed in (True, False):
                actual = dict(wpt.frame(ONLY).expected, id=9, columns=2 if passed else 3)
                with (patch.object(Path, "read_bytes", side_effect=[ref, page]),
                      patch.object(wpt.common, "native", return_value=[actual]) as native,
                      redirect_stdout(StringIO()) as out):
                    self.assertEqual(wpt.main(), 0 if passed else 1)
                native.assert_called_once_with("grid_clip_break_wpt_test", "CGPUI_GRID_CLIP_BREAK_RESULT")
                check.assert_called_with(ROOT)
                report = json.loads(out.getvalue())
                self.assertTrue(report["supplemental"])
                self.assertEqual(report["passed"], passed)
                self.assertEqual("error" in report["cases"][0], not passed)
            for data in ([ref + b" ", page], [ref, page + b" "]):
                with patch.object(Path, "read_bytes", side_effect=data), self.assertRaisesRegex(ValueError, "digest"):
                    wpt.panels(ROOT, ROOT)
