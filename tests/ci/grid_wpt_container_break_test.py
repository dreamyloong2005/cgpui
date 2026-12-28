"""The Grid's solid background and the surrounding blocks are distinct paint."""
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
import grid_container_break_wpt as wpt

OVER = '<div style="height:50px"><div style="height:100px;background:green"></div></div>'
BLOCK = '<div style="height:50px;background:green"></div>'
MASK = '<div style="position:absolute;left:0;bottom:0;width:50px;height:50px;background:green"></div>'
FIRST = [0, 0, 0, 50, 100]
LAST = [1, 0, 0, 50, 100]


def source(style, *, before="", children="", after="", host="columns:2;column-gap:0"):
    return f"""<link rel="match" href="../../reference/ref-filled-green-100px-square.xht">
        <div style="background:red;position:relative;width:100px;height:100px;{host}">
          {before}<div style="display:grid;background:green;{style}">{children}</div>{after}
        </div>"""


def row(rects, *, blocks=None, rows=0, forced=None, avoid=False, columns=2):
    return dict(columns=columns, rects=rects, blocks=blocks or [], rows=rows, forced=forced or [],
                avoid=avoid, deferred=avoid)


class ContainerBreak(unittest.TestCase):
    def test_supplemental_only(self):
        dev = ROOT / "scripts/dev"
        for path in [dev / "grid_wpt.py", dev / "grid_break_wpt.py", *(dev / "grid_wpt_support").glob("*.py")]:
            self.assertNotIn("grid_container_break_wpt", path.read_text(encoding="utf-8"))
        code = Path(wpt.__file__).read_text(encoding="utf-8")
        self.assertLessEqual(len(code.splitlines()), 140)
        for shared in ("common.check_reference(", "common.source(", "common.compare(", "common.run("):
            self.assertIn(shared, code)
        self.assertEqual(set(wpt.PIN), {1, 2, 3, 4, 5, 10, 11})
        with self.assertRaises(ValueError):
            wpt.common.index([dict(id=n) for n in wpt.common.PIN], wpt.PIN)

    def test_no_items_still_paints_the_grid(self):
        for n, css in enumerate(("height:200px", "grid-template-rows:200px")):
            frame = wpt.frame(source(css))
            self.assertEqual(wpt.compare(frame, row([FIRST, LAST], rows=n)), 0)
            self.assertEqual(wpt.compare(frame, row([FIRST], rows=n)), 5000)
            with self.assertRaisesRegex(ValueError, "rows"):
                wpt.compare(frame, row([FIRST, LAST], rows=1-n))
            with self.assertRaisesRegex(ValueError, "background"):
                wpt.compare(frame, row([], rows=n))
            with self.assertRaisesRegex(ValueError, "overlapping"):
                wpt.compare(frame, row([FIRST, LAST, FIRST], rows=n))
        with self.assertRaisesRegex(ValueError, "green Grid"):
            wpt.frame(source("height:200px", children=BLOCK))

    def test_defer_grid_but_not_host_overflow(self):
        frame = wpt.frame(source("height:100px;break-inside:avoid", before=OVER))
        actual = row([LAST], blocks=[FIRST], avoid=True)
        self.assertEqual(wpt.compare(frame, actual), 0)
        for changes in (dict(avoid=False), dict(deferred=False), dict(deferred=1), dict(forced=[0]),
                        dict(blocks=[LAST], rects=[FIRST]), dict(blocks=[], rects=[FIRST, LAST])):
            with self.assertRaises(ValueError):
                wpt.compare(frame, dict(actual, **changes))

    def test_empty_edges_stay_distinct(self):
        leading = wpt.frame(source("height:300px;break-before:column", before=OVER,
                                   host="columns:4;column-gap:0"))
        rects = [[n, 0, 0, 25, 100] for n in range(4)]
        first = row(rects[1:], blocks=rects[:1], forced=[0], columns=4)
        trailing = wpt.frame(source("height:50px;break-after:column", after=OVER + MASK))
        last = row([[0, 0, 0, 50, 50]], blocks=[LAST], forced=[1])
        self.assertEqual(wpt.compare(leading, first), 0)
        self.assertEqual(wpt.compare(trailing, last), 0)
        for frame, actual, bad in ((leading, first, [1]), (trailing, last, [0])):
            with self.assertRaisesRegex(ValueError, "boundaries"):
                wpt.compare(frame, dict(actual, forced=bad))

    def test_peers_propagate_to_opposite_edges(self):
        style = "height:50px;grid-template-columns:auto auto"
        host = "column-fill:auto;columns:2;gap:0"
        start = wpt.frame(source(style, host=host, before=BLOCK, after=BLOCK + MASK,
                                 children='<div></div><div style="break-before:column"></div>'))
        end = wpt.frame(source(style, host=host, after=BLOCK + BLOCK + MASK,
                               children='<div style="break-after:column"></div><div></div>'))
        a, b, c = [0, 0, 0, 50, 50], [1, 0, 0, 50, 50], [1, 0, 50, 50, 50]
        self.assertEqual(wpt.compare(start, row([b], blocks=[a, c], rows=1, forced=[0])), 0)
        self.assertEqual(wpt.compare(end, row([a], blocks=[b, c], rows=1, forced=[1])), 0)
        with self.assertRaisesRegex(ValueError, "block paint"):
            wpt.compare(start, row([a], blocks=[b, c], rows=1, forced=[0]))

    def test_cli_pins_and_reports(self):
        page = source("height:200px").encode()
        ref = b"<html><style>div { background-color:green; height:100px; width:100px; }</style></html>"
        with (patch.object(wpt, "PIN", {1: sha256(page).hexdigest()}),
              patch.object(wpt.common, "REFERENCE_SHA", sha256(ref).hexdigest()),
              patch.object(wpt.common, "urlopen", side_effect=AssertionError("offline")),
              patch.object(sys, "argv", ["probe", "--wpt-root", str(ROOT), "--fixtures", str(ROOT)])):
            for passed in (True, False):
                actual = dict(row([FIRST, LAST]), id=1, deferred=not passed)
                with (patch.object(Path, "read_bytes", side_effect=[ref, page]),
                      patch.object(wpt.common, "native", return_value=[actual]) as native,
                      redirect_stdout(StringIO()) as output):
                    self.assertEqual(wpt.main(), 0 if passed else 1)
                native.assert_called_once_with("grid_container_break_wpt_test", "CGPUI_GRID_CONTAINER_BREAK_RESULT")
                report = json.loads(output.getvalue())
                self.assertTrue(report["supplemental"])
                self.assertEqual(report["passed"], passed)
                self.assertEqual(report["cases"][0]["rects"], [FIRST, LAST])
                self.assertEqual("error" in report["cases"][0], not passed)
            with patch.object(Path, "read_bytes", side_effect=[ref, page + b" "]), self.assertRaises(ValueError):
                wpt.panels(ROOT, ROOT)
