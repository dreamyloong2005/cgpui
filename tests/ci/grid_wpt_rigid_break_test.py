"""Keep rigid row geometry, fragment paint and visible overflow independently checked."""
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
import grid_rigid_break_wpt as wpt

TRACKS = {14: "minmax(0, auto)", 16: "minmax(0, 1fr)", 17: "200px"}


def source(track=TRACKS[14], first=50):
    height = "" if track == "200px" else "height:200px;"
    lines = "".join(f'<div style="display:inline-block;width:50px;height:{h}px"></div>'
                    for h in (first, 100, 100))
    return f"""<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
        <div style="position:relative;width:100px;height:100px;columns:2;column-gap:0;background:red">
          <div style="display:grid;{height}grid-template-rows:{track}">
            <div style="line-height:0;background:green">{lines}</div>
          </div>
        </div>"""


class RigidBreak(unittest.TestCase):
    def test_distinct_pins_outside_the_css_grid_gate(self):
        dev = ROOT / "scripts/dev"
        for path in [dev / "grid_wpt.py", *(dev / "grid_wpt_support").glob("*.py"),
                     *(p for p in dev.glob("grid*break_wpt.py") if p.name != "grid_rigid_break_wpt.py")]:
            self.assertNotIn("grid_rigid_break_wpt", path.read_text(encoding="utf-8"))
        self.assertEqual(wpt.PIN.keys(), TRACKS.keys())
        self.assertEqual(len(set(wpt.PIN.values())), 3)
        self.assertLessEqual(len(Path(wpt.__file__).read_text(encoding="utf-8").splitlines()), 105)
        with (patch.object(wpt.common, "check_reference") as reference,
              patch.object(wpt.common, "source", side_effect=map(source, TRACKS.values())) as load):
            wpt.panels(ROOT, None)
        reference.assert_called_once_with(ROOT)
        for n, call in zip(TRACKS, load.call_args_list, strict=True):
            path = f"css/css-break/grid/grid-item-fragmentation-{n:03}.html"
            self.assertEqual(call.args, (path, wpt.PIN[n], ROOT, None))

    def test_cli_rejects_source_drift_and_ink_in_third_column(self):
        page = source().encode()
        case = wpt.frame(page.decode())
        with (patch.object(wpt, "PIN", {14: sha256(page).hexdigest()}),
              patch.object(wpt.common, "check_reference"),
              patch.object(sys, "argv", ["probe", "--wpt-root", str(ROOT), "--fixtures", str(ROOT)])):
            for extra in ([], [[2, 2, 0, 0, 50, 100, 1]]):
                row = dict(case.expected, id=14, rects=case.expected["rects"] + extra)
                with (patch.object(Path, "read_bytes", return_value=page),
                      patch.object(wpt.common, "native", return_value=[row]) as native,
                      redirect_stdout(StringIO()) as output):
                    self.assertEqual(wpt.main(), 1 if extra else 0)
                native.assert_called_once_with("grid_rigid_break_wpt_test", "CGPUI_GRID_RIGID_BREAK_RESULT")
                report = json.loads(output.getvalue())
                self.assertTrue(report["supplemental"])
                self.assertEqual(report["passed"], not extra)
                self.assertEqual(report["cases"][0]["differing_pixels"], 5000 if extra else 0)
            with patch.object(Path, "read_bytes", return_value=page + b" "), self.assertRaisesRegex(ValueError, "digest"):
                wpt.panels(ROOT, ROOT)

    def test_unequal_inputs_same_fixed_extent_and_transparent_overflow(self):
        for n, track, specified in ((14, 0, 200), (16, 1, 200), (17, 200, 0)):
            case = wpt.frame(source(TRACKS[n]))
            row = dict(page=100, columns=3, extent=200, overflow=300, track=track, specified_height=specified,
                       size=[50, 200], rows=[[0, 200]], item=[0, 0, 50, 200],
                       lines=[[0, 0, 50, 50], [0, 50, 50, 100], [0, 150, 50, 100]],
                       clips=[[0, -1, 0, 0, 50, 50, 0, 0], [0, -1, 0, 50, 50, 100, 1, 0],
                              [0, -1, 0, 150, 50, 100, 2, 0]],
                       fills=[[0, 0, 50, 50, 1]], rects=[[0, 0, 0, 0, 50, 50, 1], [1, 1, 0, 0, 50, 100, 1]])
            self.assertEqual(wpt.compare(case, row), 0)
            self.assertEqual(wpt.compare(case, dict(row, rects=row["rects"][:-1])), 5000)
            for change in (dict(track=int(not track)), dict(track=bool(track)), dict(specified_height=not specified),
                           dict(extent=250), dict(overflow=250), dict(item=[0, 0, 50, 250]), dict(columns=2),
                           dict(lines=row["lines"][:-1]), dict(clips=row["clips"][:-1]),
                           dict(clips=row["clips"][:-1] + [[0, -1, 0, 150, 50, 50, 2, 0]]),
                           dict(fills=[]), dict(fills=[[1, 0, 50, 50, 1]]), dict(fills=[[0, 0, 50, 50, True]]),
                           dict(rects=row["rects"] + [row["rects"][-1]])):
                with self.assertRaises(ValueError):
                    wpt.compare(case, dict(row, **change))

    def test_blank_space_comes_from_first_line_not_case_id(self):
        case = wpt.frame(source(first=30))
        self.assertEqual(case.expected["clips"][-1], [0, -1, 0, 130, 50, 100, 2, 0])
        self.assertEqual(case.expected["fills"], [[0, 0, 30, 70, 1]])
        self.assertEqual(case.expected["overflow"], 300)
        self.assertEqual(wpt.compare(case, case.expected), 0)

    def test_unsupported_shapes_fail_closed(self):
        for before, after in (("match", "mismatch"), ("column-gap:0", "column-gap:1px"),
                              ("line-height:0", "line-height:1"), ("green", "red"),
                              ("height:200px;", ""), ("height:200px", "height:250px"),
                              (TRACKS[14], "minmax(0, 2fr)"), ("inline-block", "block"),
                              ("width:50px", "width:40px"), ("height:50px", "height:100px"),
                              ("width:50px;height:100px", "width:50px;height:99px")):
            with self.assertRaises(ValueError):
                wpt.frame(source().replace(before, after))
        with self.assertRaises(ValueError):
            wpt.frame(source(TRACKS[17]).replace("display:grid", "display:grid;height:200px"))
