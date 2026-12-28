"""Supplemental CSS Break Grid checks: do not confuse a natural cut with a forced one."""
from hashlib import sha256
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/dev"))
import grid_break_wpt as wpt

SOURCE = """<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
<div style="width:100px;height:100px;columns:2;column-gap:0;column-fill:auto;background:red">
  <div style="display:grid;grid-template-rows:50px 100px">
    <div style="background:green"></div>
    <div style="background:green;break-before:avoid;display:grid;grid-template-columns:auto auto">
      <div></div><div style="break-before:column"></div>
    </div>
  </div>
  <div style="position:absolute;background:green;left:0;bottom:0;width:50px;height:50px"></div>
</div>"""


def panel(grid, styles, masks=()):
    items = "".join(f'<div style="background:green;{style}"></div>' for style in styles)
    overlays = "".join(f'<div style="position:absolute;background:green;width:50px;{mask}"></div>'
                       for mask in masks)
    return wpt.frame(f"""<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
        <div style="position:relative;width:100px;height:100px;columns:2;column-gap:0;background:red">
          <div style="display:grid;{grid}">{items}</div>{overlays}
        </div>""")


class BreakGrid(unittest.TestCase):
    def setUp(self):
        self.frame = wpt.frame(SOURCE)
        self.row = dict(id=46, columns=2, forced=[1],
                        rects=[[0, 0, 0, 50, 50], [1, 0, 0, 50, 100]])

    def test_isolated_from_acceptance(self):
        support = ROOT / "scripts/dev/grid_wpt_support"
        helpers = ("break_panels", "break_tracks")
        for path in [support.parent / "grid_wpt.py", *support.glob("*.py")]:
            code = path.read_text(encoding="utf-8")
            self.assertNotIn("grid_break_wpt", code)
            if path.stem not in helpers:
                for name in helpers:
                    self.assertNotIn(name, code)
        driver = Path(wpt.__file__).read_text(encoding="utf-8")
        self.assertLessEqual(len(driver.splitlines()), 180)
        self.assertNotIn("class Boxes", driver)
        for name in helpers:
            code = (support / f"{name}.py").read_text(encoding="utf-8")
            self.assertLessEqual(len(code.splitlines()), 135)
            self.assertNotIn("subprocess", code)

    def test_overlay_and_coverage(self):
        self.assertEqual(wpt.compare(self.frame, self.row), 0)
        self.row["rects"][1][4] -= 1
        self.row["rects"].append([1, 0, 99, 49, 1])
        self.assertEqual(wpt.compare(self.frame, self.row), 1)
        self.row["rects"].append([1, 0, 99, 49, 1])
        self.assertEqual(wpt.compare(self.frame, self.row), 1)

    def test_column_bounds(self):
        for rect in ([2, 0, 0, 50, 50], [0, 0, 0, 51, 50], [0, -1, 0, 50, 1],
                     [0, 0, 99, 50, 2], [0, 0, 0, 0, 5], [0, 0.1, 0, 50, 1]):
            with self.subTest(rect=rect), self.assertRaises(ValueError):
                wpt.compare(self.frame, dict(self.row, rects=self.row["rects"] + [rect]))
        with self.assertRaises(ValueError):
            wpt.compare(self.frame, dict(self.row, columns=3))

    def test_natural_cut_is_not_forced(self):
        for bad in ([], [True], [1, 1]):
            with self.assertRaises(ValueError):
                wpt.compare(self.frame, dict(self.row, forced=bad))
        # A second child in a block, unlike a first-row peer, breaks internally.
        block = SOURCE.replace("display:grid;grid-template-columns:auto auto", "")
        right = block.replace("left:0", "right:0")
        self.assertEqual(wpt.compare(wpt.frame(right), dict(self.row, forced=[])), 2500)

    def test_natural_splits_and_parallel_items(self):
        solid = [[0, 0, 0, 50, 100], [1, 0, 0, 50, 100]]
        reordered = panel("", ["height:50px", "height:150px;grid-row-start:1"])
        parallel = panel("grid-template-columns:auto auto", ["", "height:200px"])
        self.assertEqual(wpt.compare(panel("", ["min-height:200px"]), dict(self.row, forced=[], rects=solid)), 0)
        self.assertEqual(wpt.compare(reordered, dict(self.row, forced=[],
                         rects=[[1, 0, 50, 50, 50], solid[0], [1, 0, 0, 50, 50]])), 0)
        self.assertEqual(wpt.compare(parallel, dict(self.row, forced=[],
                         rects=[[i, x, 0, 25, 100] for i in (0, 1) for x in (0, 25)])), 0)
        for frame in (reordered, parallel):
            with self.assertRaisesRegex(ValueError, "fragments"):
                wpt.compare(frame, dict(self.row, forced=[], rects=solid))

    def test_absolute_masks_and_alignment(self):
        grid = "grid-template-rows:200px"
        leading = "left:0;top:0;height:50px"
        trailing = "right:0;bottom:0;height:50px"
        for style in ("align-self:end", "margin-top:auto"):
            frame = panel(grid, ["height:100px;" + style], ["left:0;top:0;height:100px"])
            self.assertEqual(wpt.compare(frame, dict(self.row, forced=[], rects=[[1, 0, 0, 50, 100]])), 0)
        for style in ("align-self:center", "margin:auto 0"):
            frame = panel(grid, ["height:100px;" + style], [leading, trailing])
            self.assertEqual(frame.masks, [[0, 0, 50, 50], [50, 50, 50, 50]])
            self.assertEqual(wpt.compare(frame, dict(self.row, forced=[],
                             rects=[[0, 0, 50, 50, 50], [1, 0, 0, 50, 50]])), 0)
        margin = panel(grid, ["margin-top:50px"], [leading])
        self.assertEqual(wpt.compare(margin, dict(self.row, forced=[],
                         rects=[[0, 0, 50, 50, 50], [1, 0, 0, 50, 100]])), 0)
        for mask in (leading + ";bottom:0", "top:0;height:50px", "right:0;top:0;height:101px"):
            with self.assertRaisesRegex(ValueError, "overlay"):
                panel(grid, ["margin-top:50px"], [mask])

    def test_full_green_can_still_be_wrong(self):
        for extra in ([0, 0, 50, 50, 50], [1, 0, 0, 50, 100]):
            with self.assertRaisesRegex(ValueError, "overlapping"):
                wpt.compare(self.frame, dict(self.row, rects=self.row["rects"] + [extra]))

    def test_block_continuations_preserve_each_fill(self):
        frame = wpt.frame("""<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
            <div style="width:100px;height:100px;columns:2;column-fill:auto;column-gap:0;background:red">
              <div style="display:grid;grid-template-columns:25px 25px;grid-template-areas:'a b' 'c c'">
                <div style="background:green;grid-area:b">
                  <div style="height:30px"></div><div style="height:50px;break-before:column"></div>
                </div>
                <div style="background:green;grid-area:a"></div>
                <div style="background:green;grid-area:c;height:50px"></div>
              </div>
            </div>""")
        rects = [[0, 0, 0, 25, 80], [0, 0, 80, 25, 20], [1, 0, 0, 25, 50],
                 [0, 25, 0, 25, 30], [0, 25, 30, 25, 70], [1, 25, 0, 25, 50], [1, 0, 50, 50, 50]]
        self.assertEqual(wpt.compare(frame, dict(self.row, forced=[], rects=rects)), 0)
        with self.assertRaisesRegex(ValueError, "fragments"):
            wpt.compare(frame, dict(self.row, forced=[], rects=[[0, 0, 0, 25, 100]] + rects[2:]))

    def test_internal_breaks_use_the_remaining_column_space(self):
        frame = wpt.frame("""<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
            <div style="width:100px;height:100px;columns:4;column-fill:auto;column-gap:0;background:red">
              <div style="display:grid;grid-template-columns:25px">
                <div style="background:green">
                  <div style="height:30px"></div><div style="height:50px;break-before:column"></div>
                </div>
                <div style="background:green">
                  <div style="height:30px"></div><div style="height:10px;break-before:column"></div>
                </div>
                <div style="background:green;height:190px"></div>
              </div>
            </div>""")
        rects = [[0, 0, 0, 25, 30], [0, 0, 30, 25, 70], [1, 0, 0, 25, 50], [1, 0, 50, 25, 30],
                 [1, 0, 80, 25, 20], [2, 0, 0, 25, 10], [2, 0, 10, 25, 90], [3, 0, 0, 25, 100]]
        self.assertEqual(wpt.compare(frame, dict(columns=4, forced=[], rects=rects)), 0)

    def test_overflow_and_avoid_do_not_force_a_row(self):
        margin = panel("grid-template:100px 100px / 50px;grid-template-areas:'a' 'b'",
                       ["grid-area:a;height:100px;margin-top:100px", "grid-area:a;height:100px"])
        avoid = panel("grid-template:50px 100px / 50px", ["height:100px", "break-inside:avoid"])
        peers = panel("grid-template:50px 100px / 25px 25px;grid-template-areas:'a a' 'b c'",
                      ["grid-area:a;height:100px", "grid-area:b", "grid-area:c;break-inside:avoid"])
        for frame in (margin, avoid, peers):
            rects = [[0, 0, 0, 50, 100]]
            rects += [[1, 0, 0, 25, 100], [1, 25, 0, 25, 100]] if frame is peers else [[1, 0, 0, 50, 100]]
            self.assertEqual(wpt.compare(frame, dict(self.row, forced=[], rects=rects)), 0)
            with self.assertRaisesRegex(ValueError, "boundaries"):
                wpt.compare(frame, dict(self.row, rects=rects))

    def test_row_peer_precedence_with_spans(self):
        grid = "grid-template-columns:25px 25px;grid-template-rows:50px 100px"
        span = "grid-column:1 / span 2"
        for styles in ([span, "break-before:avoid", "break-before:column"],
                       ["break-after:avoid", "break-after:column", span],
                       ["break-after:avoid", "break-after:avoid", span + ";break-before:column"]):
            frame = panel(grid, styles, ["left:0;bottom:0;height:50px"])
            rects = ([[0, 0, 0, 50, 50], [1, 0, 0, 25, 100], [1, 25, 0, 25, 100]] if styles[0] == span else
                     [[0, 0, 0, 25, 50], [0, 25, 0, 25, 50], [1, 0, 0, 50, 100]])
            self.assertEqual(wpt.compare(frame, dict(self.row, rects=rects)), 0)
            with self.assertRaisesRegex(ValueError, "boundaries"):
                wpt.compare(frame, dict(self.row, forced=[2], rects=rects))
            with self.assertRaisesRegex(ValueError, "fragments"):
                wpt.compare(frame, self.row)

    def test_all_panels_once(self):
        rows = [dict(self.row, id=n) for n in wpt.PIN]
        self.assertEqual(set(wpt.index(rows)), {1, 2, 3, 4, 5, 6, 7, 9, 26, 28, 29, 32, 33, 34,
                                                40, 42, 44, 45, 46, 47, 48})
        for bad in (rows[1:], [*rows, rows[0]], [*rows[1:], rows[1]], [*rows, dict(self.row, id=49)]):
            with self.assertRaises(ValueError):
                wpt.index(bad)

    def test_source_and_reference_are_pinned(self):
        ref = b"<html><style>div { background-color:green; height:100px; width:100px; }</style></html>"
        page = SOURCE.encode()
        with (patch.object(wpt, "REFERENCE_SHA", sha256(ref).hexdigest()),
              patch.object(wpt, "PIN", {46: sha256(page).hexdigest()}),
              patch.object(wpt, "urlopen", side_effect=AssertionError("offline"))):
            with patch.object(Path, "read_bytes", side_effect=[ref, page]):
                self.assertEqual(wpt.panels(ROOT, None), {46: self.frame})
            for changed in ([ref, page+b"\n"], [ref+b"\n", page]):
                with patch.object(Path, "read_bytes", side_effect=changed), self.assertRaisesRegex(ValueError, "digest"):
                    wpt.panels(ROOT, None)
