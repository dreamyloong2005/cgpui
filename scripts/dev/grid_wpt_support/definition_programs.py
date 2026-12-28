"""Retained layout flushes, conditional widths and used-track logs."""
from hashlib import sha256
import re

from . import boxes, cascade, diagram, reference, reftest_resize, viewport
from .reftest_header import DiagramFixture, caption, stylesheet
from .reftest_sources import source

POSITION = "grid-definition/grid-auto-repeat-positioned-container-001.html"
MAXIMUM = "grid-definition/grid-repeat-max-width-001.html"
RESIZE = "grid-definition/grid-auto-repeat-dynamic-003.html"
NAMES = {RESIZE, POSITION, MAXIMUM}
_PIN = {
    POSITION: "89f134ed1ebc277b805497f08424642fa47adf0b646684e12f2c74e689cd1fe8",
    MAXIMUM: "fbf58e2ccc26bcf522e622cbf614ba1fc5ff1772af1dcc640b287dc15c9f5068",
}


def _source(grid, name):
    if name == RESIZE:
        return reftest_resize.source(grid/name, grid)
    if sha256((grid/name).read_bytes()).hexdigest() != _PIN.get(name):
        raise ValueError("unreviewed conditional repeat script")
    doc = DiagramFixture(grid/name, grid)
    if doc.stack or doc.loose_text or doc.special or len(doc.scripts) != 1:
        raise ValueError("incomplete repeat program")
    return dict(nodes=doc.nodes, selector="*", css=stylesheet(doc.css), script=doc.scripts[0], check_wrapper=True)


def _resize(test, a):
    target, axis, after = test["resize"]
    nodes = test["nodes"]
    if (axis != "height" or target != 1 or [n["parent"] for n in nodes] != [-1, -1, 1] or
            any(n["tag"] != "div" or n["text"].strip() for n in nodes[1:]) or
            a[1].keys() != {"width", "height", "selected"} or a[2].get("display") != "inline-grid" or
            a[2].keys() != {"display", "grid-template-columns", "grid-template-rows", "aspect-ratio",
                            "min-height", "background-color", "selected"} or not a[2]["min-height"].endswith("%")):
        raise ValueError("expected a single aspect-ratio repeat resize")
    child = dict(a[2])
    ratio = child.pop("aspect-ratio")
    before, final = (boxes.root_box(child, a[1] | {"height": h})["min_height"] for h in (a[1]["height"], after))
    child.pop("min-height")
    row = diagram.request([dict(nodes[2], parent=-1)], [child], 0, parent=a[1])
    row["context"].update(declarations="aspect-ratio:"+ratio, initial_minimum=before, final_minimum=final)
    return row | dict(property="definition-aspect", to=axis)


def _position(nodes, styles, test):
    if ([n["parent"] for n in nodes] != [-1, -1, -1, 2]+[3]*5 or nodes[1]["attrs"] != {"id": "log"} or
            nodes[1]["tag"] != "pre" or nodes[3]["attrs"].get("id") != "grid" or
            any(n["tag"] != "div" or n["text"].strip() for n in nodes[2:])):
        raise ValueError("invalid positioned container")
    frame, grid = styles[2], dict(styles[3])
    if test:
        if (frame.keys() != {"position", "width", "height", "selected"} or frame["position"] != "relative" or
                grid.get("position") != "absolute" or any(grid.get(k) != "0px" for k in reference.SIDES) or
                "width" in grid or "height" in grid):
            raise ValueError("expected four zero insets")
        # Opposing definite insets stretch the marginless abspos grid.
        size = boxes.root_box(grid, frame)
        for key in ("position", *reference.SIDES):
            del grid[key]
        for axis in ("width", "height"):
            grid[axis] = str(size[axis])+"px"
    elif frame != {"selected": True}:
        raise ValueError("expected an ordinary block wrapper")
    local = [dict(n, parent=-1 if i == 0 else 0) for i, n in enumerate(nodes[3:])]
    return diagram.request(local, [grid, *styles[4:]], 0)


def pair(grid, name, ref, browser):
    test, other = _source(grid, name), source(grid/ref, grid)
    a, b = cascade.computed_styles([test, other], browser)
    left, right = test["nodes"], other["nodes"]
    if (any(viewport.origin(s, diagram=True) is not False for s in (a, b)) or
            caption(left, a) != caption(right, b) or caption(left, a)[1] != 1):
        raise ValueError("unpaired auto-repeat viewport or header")
    if name == POSITION:
        if a[1] != b[1] or left[1]["text"] or not right[1]["text"].startswith("grid: "):
            raise ValueError("unpaired track log")
        return _position(left, a, True) | dict(property="definition-log", reference=ref,
            expected_log=right[1]["text"], reference_case=_position(right, b, False))
    if name == RESIZE:
        row = _resize(test, a)
    else:
        # The script flushes layout, reads gridTemplateColumns and
        # conditionally changes the width of this very same nested Grid.
        match = re.search(r'gridTemplateColumns === "(\d+px)".*?grid\.style\.width = "(min-content)"',
                          test["script"], re.S)
        if not match or left[2]["attrs"] != {"class": "grid"}:
            raise ValueError("missing repeat condition")
        row = diagram.request(left, a, 1) | dict(property="definition-width",
                                                underlying=match[1], to="width:"+match[2])
    return row | dict(reference=ref, expected_rectangles=reference.rectangles(right, b))


def compare(row, data, refs, paint_compare):
    log, separator, paint = data.partition(" | ")
    if not separator or log != row["expected_log"]:
        return dict(status="failed", error="different computed track log", actual_log=log)
    return paint_compare(dict(row, property=""), paint, refs) | dict(actual_log=log)
