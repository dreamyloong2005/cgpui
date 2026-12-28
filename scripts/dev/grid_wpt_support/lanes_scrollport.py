"""Paired auto-scroll WPT diagrams: native client, overflow and clipped RGBA commands."""
import math
import re

from . import boxes, diagram, lanes_diagram, protocol, reference
from .layout_scroll_frames import CLASSIC

FIELDS = {"display", "width", "height", "selected", "background-color"}
AUTO = {"overflow-x": "auto", "overflow-y": "auto"}
GRID = {"grid-template-columns", "grid-template-rows", "grid-auto-flow"}
ALPHA = re.compile(r"rgba\((\d+), (\d+), (\d+), (0\.\d+)\)")


def _tree(nodes, styles, start, actual):
    element = styles[start]
    display = element.get("display", "block")
    if ((display != "grid-lanes" if actual else display not in ("grid", "block")) or
            not AUTO.items() <= element.items() or not {"width", "height"} <= element.keys() or
            nodes[start]["text"].strip(reference.SPACE) or len(nodes)-start > 33 or
            any(n["tag"] != "div" or "image" in n for n in nodes[start:])):
        raise ValueError("expected an independent auto-scroll diagram")
    clean = [{k: v for k, v in element.items() if k not in AUTO}]
    fields = FIELDS if display == "block" else FIELDS | GRID | lanes_diagram.EDGES | {"box-sizing"}
    if actual:
        fields |= {"fit-tolerance"}
    if (clean[0].keys() - fields or not all(element[k].endswith("px") for k in boxes.SIDES)
            or display == "block" and len(nodes)-start != 2):
        raise ValueError("unsupported auto-scroll root")
    alphas = []
    for n, s in zip(nodes[start+1:], styles[start+1:], strict=True):
        if (n["parent"] != start or n["text"].strip(reference.SPACE) or
                s.get("display", "block") != "block" or not {"width", "height"} <= s.keys()
                or s.keys() - FIELDS - {"margin-top", "margin-left"}
                or any(boxes.px(s[k]) < 0 for k in s.keys() & {"width", "height", "margin-top", "margin-left"})):
            raise ValueError("expected fixed scroll children")
        child = dict(s)
        alpha = 1.0
        if m := ALPHA.fullmatch(s.get("background-color", "")):
            alpha = float(m[4])
            if not 0 < alpha < 1:
                raise ValueError("invalid child opacity")
            child["background-color"] = f"rgb({m[1]}, {m[2]}, {m[3]})"
        alphas.append(alpha)
        clean.append(child)
    if display == "block":
        if clean[1].keys() - {"width", "height", "selected"}:
            raise ValueError("expected an undecorated block spacer")
        clean[0]["display"] = "grid"
    css = [*styles[:start], *clean]
    out = (lanes_diagram.request(nodes, css, start, False) if actual else
           diagram.request(nodes, css, start))
    out["context"].update(bar_width=CLASSIC["gutter_width"], bar_height=CLASSIC["gutter_height"],
                          block_spacer=display == "block")
    for box, alpha in zip(out["children"], alphas, strict=True):
        if "fill_r" in box:
            box["fill_alpha"] = alpha
    out["property"] = "lane-scrollport"
    return out


def request(nodes, styles, ref, css, name, caption):
    header, root = caption(nodes, styles)
    other, match = caption(ref, css)
    if header != other:
        raise ValueError("different explanatory paragraphs")
    actual = _tree(nodes, styles, root, True)
    target = _tree(ref, css, match, False)
    actual.update(reference=name, reference_case=target)
    return actual


def _read(data, request):
    header, sep, commands = data.partition(":")
    values = list(map(float, header.split()))
    if not sep or len(values) != 8 or not all(math.isfinite(x) and x > 0 for x in values):
        raise ValueError("invalid native scroll dimensions")
    w, h, cw, ch, sw, sh, dx, dy = values
    if (cw > sw or ch > sh or w-cw != (dx if sh > ch else 0) or
            h-ch != (dy if sw > cw else 0) or dx != request["context"]["bar_width"]
            or dy != request["context"]["bar_height"]):
        raise ValueError("inconsistent auto-scroll state")
    raw = list(map(float, commands.split()))
    if not raw or len(raw) % 8 or not all(map(math.isfinite, raw)):
        raise ValueError("missing or invalid scroll paint")
    paint = [raw[i:i+8] for i in range(0, len(raw), 8)]
    if any(w <= 0 or h <= 0 or not all(0 <= c <= 1 for c in rgba) for x, y, w, h, *rgba in paint):
        raise ValueError("invalid scroll paint command")
    return dict(frame=values[:2], client=values[2:4], scroll=values[4:6], gutters=values[6:], paint=paint)


def compare(case, value, references):
    ref = case.get("reference_case")
    if (not ref or len(references) != 1 or references[0][0] != "ok" or
            protocol.request(0, case) == protocol.request(0, ref)):
        return dict(status="failed", error="missing independent scroll reference")
    try:
        a = _read(value, case)
        b = _read(references[0][1], ref)
        return dict(status="passed" if a == b else "failed", actual=a, reference_paint=b,
                    comparison="exact native scroll dimensions and ordered clipped RGBA fills")
    except ValueError as error:
        return dict(status="failed", error=str(error))
