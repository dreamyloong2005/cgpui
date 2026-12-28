"""Independent checks for natural continuation of pre-laid-out line boxes."""
from hashlib import sha256
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
import grid_line_break_wpt as wpt


def source(items, tracks="", *, columns=2, mask=""):
    overlay = f'<div style="background:green;position:absolute;width:25px;left:25px;{mask}"></div>' if mask else ""
    return f"""<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
        <div style="position:relative;width:100px;height:100px;columns:{columns};column-gap:0;background:red">
          <div style="display:grid;{tracks}">{items}</div>{overlay}
        </div>"""


def lines(first, last, width=25, css=""):
    return f"""<div style="background:green;line-height:0;{css}">
          <div style="display:inline-block;width:{width}px;height:{first}px"></div>
          <div style="display:inline-block;width:{width}px;height:{last}px"></div>
        </div>"""


def block(css):
    return f'<div style="background:green;{css}"></div>'


def row(heights, sources, rects, fills, columns=2):
    return dict(columns=columns, extent=columns * 100, overflow=columns * 100, rows=heights,
                sources=sources, rects=rects, fills=fills, forced=[], forced_slices=[])


class LineBreak(unittest.TestCase):
    def test_supplemental_only(self):
        dev = ROOT / "scripts/dev"
        for path in [dev / "grid_wpt.py", dev / "grid_break_wpt.py", dev / "grid_container_break_wpt.py",
                     *(dev / "grid_wpt_support").glob("*.py")]:
            self.assertNotIn("grid_line_break_wpt", path.read_text(encoding="utf-8"))
        self.assertEqual(set(wpt.PIN), {10, 11, 12, 13, 15, 19, 21, 23, 24, 25, 30, 31})
        self.assertTrue(wpt.PIN.keys().isdisjoint(wpt.common.PIN))
        code = Path(wpt.__file__).read_text(encoding="utf-8")
        self.assertLessEqual(len(code.splitlines()), 175)
        self.assertIn("common.compare(", code)
        self.assertIn("common.run(", code)
        with patch.object(wpt.common, "native") as native:
            wpt.native()
            native.assert_called_once_with("grid_line_break_wpt_test", "CGPUI_GRID_LINE_BREAK_RESULT")

    def test_source_pin_and_full_width_inlines(self):
        page = source(lines(50, 100, 50)).encode()
        with (patch.object(wpt, "PIN", {11: sha256(page).hexdigest()}),
              patch.object(wpt.common, "check_reference") as ref,
              patch.object(Path, "read_bytes", side_effect=[page, page + b" "])):
            self.assertEqual(wpt.panels(ROOT, ROOT)[11], wpt.frame(page.decode()))
            ref.assert_called_once_with(ROOT)
            with self.assertRaisesRegex(ValueError, "digest"):
                wpt.panels(ROOT, ROOT)
        for bad in (lines(50, 100), lines(50, 100, 50, "break-before:column"),
                    lines(50, 100, 50).replace("inline-block", "block"),
                    lines(50, 100, 50).replace("100px", "100px;break-before:column")):
            with self.assertRaises(ValueError):
                wpt.frame(source(bad))

    def test_auto_intrinsic_and_flexible_tracks(self):
        actual = row([150], [[0, 0, 50], [0, 50, 100]], [[0, 0, 0, 50, 50], [1, 0, 0, 50, 100]],
                     [[0, 0, 50, 50, 50]])
        for track in ("minmax(min-content, 10px)", "auto", "1fr", "minmax(0, auto)", "minmax(0, 1fr)"):
            case = wpt.frame(source(lines(50, 100, 50), "grid-template-rows:" + track))
            self.assertEqual(wpt.compare(case, actual), 0)
        self.assertEqual(wpt.compare(case, dict(actual, fills=[])), 2500)
        for change in (dict(forced=[1]), dict(forced_slices=[0]), dict(extent=150), dict(overflow=150),
                       dict(rows=[200]), dict(sources=[[0, 0, 50], [0, 0, 100]]),
                       dict(sources=[[False, 0, 50], [0, 50, 100]]),
                       dict(rects=actual["rects"] + actual["fills"], fills=[])):
            with self.assertRaises(ValueError):
                wpt.compare(case, dict(actual, **change))

    def test_subsequent_track_and_empty_stretched_peer(self):
        fixed = wpt.frame(source(lines(80, 30, 50) + block(""), "grid-template-rows:auto 70px"))
        self.assertEqual(wpt.compare(fixed, row([110, 70], [[0, 0, 80], [0, 80, 30], [1, 110, 70]],
                         [[0, 0, 0, 50, 80], [1, 0, 0, 50, 30], [1, 0, 30, 50, 70]], [[0, 0, 80, 50, 20]])), 0)
        empty = wpt.frame(source(block("") + lines(80, 100), "grid-template-columns:25px 25px"))
        actual = row([180], [[0, 0, 100], [0, 100, 80], [1, 0, 80], [1, 80, 100]],
                     [[0, 0, 0, 25, 100], [1, 0, 0, 25, 80], [0, 25, 0, 25, 80], [1, 25, 0, 25, 100]],
                     [[0, 25, 80, 25, 20], [1, 0, 80, 25, 20]])
        self.assertEqual(wpt.compare(empty, actual), 0)
        with self.assertRaisesRegex(ValueError, "source"):
            wpt.compare(empty, dict(actual, sources=actual["sources"][::-1]))

    def test_parallel_growth_and_end_alignment(self):
        for inset in (0, 10):
            items = lines(80, 50) + lines(60, 60, css="align-self:end" if inset else "") + block("grid-column:1 / span 2")
            case = wpt.frame(source(items, "grid-template-columns:25px 25px;grid-template-rows:auto 40px",
                                    mask="top:0;height:10px" if inset else ""))
            actual = row([130, 40], [[0, 0, 80], [0, 80, 50], [1, inset, 60], [1, 60+inset, 60], [2, 130, 40]],
                         [[0, 0, 0, 25, 80], [1, 0, 0, 25, 50], [0, 25, inset, 25, 60],
                          [1, 25, 0, 25, 60], [1, 0, 60, 50, 40]],
                         [[0, 0, 80, 25, 20], [1, 0, 50, 25, 10], [0, 25, 60+inset, 25, 40-inset]])
            self.assertEqual(wpt.compare(case, actual), 0)

    def test_named_areas_keep_dom_item_identity(self):
        items = lines(80, 50, css="grid-area:b") + block("grid-area:c;height:40px") + lines(60, 60, css="grid-area:a")
        case = wpt.frame(source(items, "grid-template-areas:'a b' 'c c'"))
        self.assertEqual(case.sources, [[0, 0, 80], [0, 80, 50], [2, 0, 60], [2, 60, 60], [1, 130, 40]])
        self.assertEqual(case.fills, [[0, 25, 80, 25, 20], [1, 25, 50, 25, 10], [0, 0, 60, 25, 40]])

    def test_avoid_after_line_growth(self):
        for first, last, middle in ((80, 90, 80), (90, 80, 30)):
            items = lines(first, last) + block(f"break-inside:avoid;height:{middle}px") + block(f"height:{200-middle}px")
            case = wpt.frame(source(items, columns=4, mask=f"bottom:0;height:{100-last}px"))
            actual = row([170, middle, 200-middle], [[0, 0, first], [0, first, last], [1, 170, middle],
                         [2, 170+middle, 100-middle], [2, 270, 100]],
                         [[0, 0, 0, 25, first], [1, 0, 0, 25, last], [2, 0, 0, 25, middle],
                          [2, 0, middle, 25, 100-middle], [3, 0, 0, 25, 100]],
                         [[0, 0, first, 25, 100-first]], 4)
            self.assertEqual(wpt.compare(case, actual), 0)
