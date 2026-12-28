"""Avoided row boundaries, transparent wrappers, and full-width span paint."""
from hashlib import sha256
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
import grid_avoid_break_wpt as wpt


def source(grid, items, mask, columns=2):
    return f"""<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
        <div style="width:100px;height:100px;columns:{columns};gap:0;column-fill:auto;background:red">
          <div style="display:grid;{grid}">{items}</div>
          <div style="background:green;position:absolute;bottom:0;width:50px;{mask}"></div>
        </div>"""


def two_lines(peer):
    grid = "line-height:0;orphans:2;widows:2"
    if peer:
        grid += ";grid-template-columns:0% 100%"
    span = ";grid-column:1 / span 2" if peer else ""
    gap = "</div><div>" if peer else ""
    return source(grid, f"""<div style="background:green;height:70px{span}"></div>
        <div style="break-before:avoid">{gap}
          <span style="background:green;display:inline-block;width:50px;height:30px"></span>
          <span style="background:green;display:inline-block;width:50px;height:70px"></span>
        </div>""", "right:0;height:30px")


def single_line(first, second, mask, columns=2):
    return source("", f"""<div style="background:green;height:{first}px"></div>
        <div style="background:green;height:{second}px"></div>
        <div style="break-before:avoid;background:green;line-height:0">
          <span style="display:inline-block;width:100%;height:60px"></span>
        </div>""", mask, columns)


def span_row(peer):
    boxes = [[0, 0, 50, 70]]
    clips = [[0, 0, 0, 50, 70, 0, 0]]
    for index, width in enumerate((0, 50) if peer else (50,), start=1):
        boxes.append([0, 70, width, 100])
        clips.extend([[index, 0, 70, width, 30, 0, 70], [index, 0, 100, width, 70, 1, 0]])
    return dict(columns=2, extent=170, forced=[], avoid=[1], items=boxes, clips=clips,
                spans=[[0, 70, 50, 30], [0, 100, 50, 70]],
                rects=[[0, 0, 0, 50, 70], [0, 0, 70, 50, 30], [1, 0, 0, 50, 70]])


class AvoidBreak(unittest.TestCase):
    def test_isolated_supplement(self):
        dev = ROOT / "scripts/dev"
        for path in [dev / "grid_wpt.py", *(dev / "grid_wpt_support").glob("*.py"),
                     dev / "grid_break_wpt.py", dev / "grid_container_break_wpt.py", dev / "grid_line_break_wpt.py"]:
            self.assertNotIn("grid_avoid_break_wpt", path.read_text(encoding="utf-8"))
        self.assertEqual(set(wpt.PIN), {35, 36, 37, 38})
        code = Path(wpt.__file__).read_text(encoding="utf-8")
        self.assertLessEqual(len(code.splitlines()), 170)
        self.assertIn("common.run(", code)
        self.assertIn("common.compare(", code)
        with patch.object(wpt.common, "native") as native:
            wpt.native()
            native.assert_called_once_with("grid_avoid_break_wpt_test", "CGPUI_GRID_AVOID_BREAK_RESULT")

    def test_source_and_transparent_wrapper(self):
        html = two_lines(False)
        page = html.encode()
        with (patch.object(wpt, "PIN", {35: sha256(page).hexdigest()}),
              patch.object(wpt.common, "check_reference") as ref,
              patch.object(Path, "read_bytes", side_effect=[page, page + b" "])):
            self.assertEqual(wpt.panels(ROOT, ROOT)[35], wpt.frame(html))
            ref.assert_called_once_with(ROOT)
            with self.assertRaisesRegex(ValueError, "digest"):
                wpt.panels(ROOT, ROOT)
        for bad in (html.replace("break-before:avoid", "background:green;break-before:avoid"),
                    html.replace("span", "div"), html.replace("widows:2", "widows:1"),
                    html.replace("background:green;display:inline-block", "display:inline-block")):
            with self.assertRaises(ValueError):
                wpt.frame(bad)

    def test_line_count_relaxes_before_avoidance(self):
        case = wpt.frame(two_lines(False))
        row = span_row(False)
        self.assertEqual(wpt.compare(case, row), 0)
        for changes in (dict(avoid=[]), dict(avoid=[True]), dict(forced=[1]), dict(extent=200),
                        dict(spans=[[0, 70, 50, 100]]), dict(clips=[[0, 0, 0, 50, 70, 0, 0]])):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(row, **changes))
        self.assertEqual(wpt.compare(case, dict(row, rects=row["rects"][:1] + [[1, 0, 0, 50, 100]])), 1500)

    def test_zero_width_peer_has_real_slices(self):
        case = wpt.frame(two_lines(True))
        row = span_row(True)
        self.assertEqual(wpt.compare(case, row), 0)
        # Replacing the peer with a break on the wrapper gives identical
        # paint but loses the parallel flow and its own zero-width clips.
        with self.assertRaisesRegex(ValueError, "items"):
            wpt.compare(case, span_row(False))
        with self.assertRaisesRegex(ValueError, "clips"):
            wpt.compare(case, dict(row, clips=[s for s in row["clips"] if s[3]]))

    def test_fitting_pair_moves_together(self):
        case = wpt.frame(single_line(50, 40, "left:0;height:50px"))
        row = dict(columns=2, extent=200, forced=[], avoid=[2], spans=[[0, 90, 50, 60]],
                   items=[[0, 0, 50, 50], [0, 50, 50, 40], [0, 90, 50, 60]],
                   clips=[[0, 0, 0, 50, 50, 0, 0], [1, 0, 50, 50, 40, 1, 0], [2, 0, 90, 50, 60, 1, 40]],
                   rects=[[0, 0, 0, 50, 50], [1, 0, 0, 50, 40], [1, 0, 40, 50, 60]])
        self.assertEqual(wpt.compare(case, row), 0)

    def test_oversized_pair_uses_previous_column_remainder(self):
        case = wpt.frame(single_line(150, 110, "right:0;height:40px", 4))
        self.assertEqual(case.panel.masks, [[50, 60, 50, 40]])
        row = dict(columns=4, extent=360, forced=[], avoid=[2], spans=[[0, 260, 25, 60]],
                   items=[[0, 0, 25, 150], [0, 150, 25, 110], [0, 260, 25, 60]],
                   clips=[[0, 0, 0, 25, 100, 0, 0], [0, 0, 100, 25, 50, 1, 0],
                          [1, 0, 150, 25, 50, 1, 50], [1, 0, 200, 25, 60, 2, 0], [2, 0, 260, 25, 60, 3, 0]],
                   rects=[[0, 0, 0, 25, 100], [1, 0, 0, 25, 50], [1, 0, 50, 25, 50],
                          [2, 0, 0, 25, 60], [3, 0, 0, 25, 60]])
        self.assertEqual(wpt.compare(case, row), 0)
        self.assertEqual(wpt.compare(case, dict(row, rects=row["rects"][:2] + row["rects"][3:])), 1250)
