"""Compare auto-overflow row lanes with the forced ordinary-grid reference."""
from hashlib import sha256
import math
import re

from . import boxes, diagram, lanes_scroll, lanes_visual_paint, protocol
from .reftest_header import DiagramFixture, stylesheet

NAME = lanes_scroll.PREFIX + "001.html"
PINS = {
    NAME: "5a599a439e5ee9bedf1f1582d14e6d0b11c359ad6e1375855f86326f92c0411f",
    NAME.replace(".html", "-ref.html"): "b021274b089b4f5c4274172c2487da79f8eb2b5ea8bee75c7f72f8b2a24ac1d0",
}


def source(path, grid):
    if sha256(path.read_bytes()).hexdigest() != PINS.get(path.relative_to(grid).as_posix()):
        raise ValueError("unreviewed nested scrollbar fixture")
    f = DiagramFixture(path, grid)
    if (f.stack or f.special or f.executable or f.loose_text or any(f.document_attrs.values()) or
            [n["parent"] for n in f.nodes] != [-1, 0, 1, 2, 3, 3, 3] or any(n["text"].strip() for n in f.nodes)):
        raise ValueError("unexpected nested scrollbar document")
    css = stylesheet(f.css)
    # These pseudo-elements have the same stationary colors on both
    # sides. Read the classic bar size from each document separately.
    height, = re.findall(r"::-webkit-scrollbar\s*\{\s*height:\s*(\d+px);", css)
    f.nodes[0]["scrollbar_height"] = boxes.px(height)
    return dict(nodes=f.nodes, css=css, check_wrapper=True, selector="*", images={})


def _frame(nodes, styles, forced):
    css = [dict(s) for s in styles]
    overflow = tuple(css[2].pop("overflow-" + axis, None) for axis in "xy")
    if (overflow != (("scroll", "hidden") if forced else ("auto", "auto")) or
            css[0].get("display") != "grid-lanes" or
            any(s.get("display") != ("grid" if forced else "grid-lanes") or
                s.get("grid-template-rows") != "subgrid" for s in css[1:4])):
        raise ValueError("unexpected nested row scroller")
    # Use the ordinary builder for the box decorations and placements
    # only. Every template including the outermost comes from its own CSS.
    for s in css[:4]:
        s["display"] = "grid"
    row = diagram.request(nodes, css, 0, flush=True)
    row.update(declarations=boxes.template(styles[0]), property="lane-nested-scroll")
    row["context"].update(grid_profile=1, forced_scroll=forced, scrollbar_height=nodes[0]["scrollbar_height"])
    child = row
    for i in range(1, 4):
        child, = child["children"]
        child["template"] = boxes.template(styles[i])
        if i == 2:
            child.update(scrollable_x=True, scrollable_y=True)
    return row


def requests(test, styles, ref, ref_styles, name, flush):
    if flush is not True:
        raise ValueError("unexpected scroller margins")
    row = _frame(test, styles, False)
    return [row | dict(reference=name, reference_case=_frame(ref, ref_styles, True))]


def _trace(request, value):
    metrics, data = value.split(" : ")
    record = tuple(map(float, metrics.split()))
    bar, x, y, w, h, sw, sh = record
    if (not all(map(math.isfinite, record)) or min(record) <= 0 or sw <= w or sh != h
            or bar != request["context"]["scrollbar_height"] or x+w > 800 or y+h+bar > 600):
        raise ValueError("invalid horizontal bar, client or scroll extent")
    atoms = lanes_visual_paint._atoms(request, data)
    # Root fill, four borders (four strips each), ratio and marker fills.
    if (len(atoms) != 19 or any(mask for _, _, mask in atoms) or
            [rgb for _, rgb, _ in atoms[-2:]] != [(0, 128, 0), (0, 0, 255)]):
        raise ValueError("incomplete nested scrollbar paint")
    return record, atoms


def compare(case, value, references):
    target = case.get("reference_case")
    if (not target or len(references) != 1 or references[0][0] != "ok" or
            protocol.request(0, case) == protocol.request(0, target)):
        return dict(status="failed", error="missing independent scrollbar reference")
    try:
        actual, paint = _trace(case, value)
        expected, other = _trace(target, references[0][1])
    except (ValueError, OverflowError, IndexError) as error:
        return dict(status="failed", error=str(error))
    info = dict(comparison="exact client, scrollbar, range and unclipped native commands",
                actual=actual, expected=expected, commands=len(paint))
    if actual != expected or paint != other:
        return info | dict(status="failed", error="different nested scrollport or paint")
    return info | dict(status="passed", differing_pixels=0)
