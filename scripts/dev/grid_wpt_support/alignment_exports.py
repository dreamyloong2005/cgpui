"""Check framed paint and exported Grid baselines against normal block flow."""
import re

from . import backdrop, diagram, reference
from .reftest_header import caption

FONT = {"selected", "font-family", "font-size", "line-height"}
FRAME = FONT | reference.BORDER | {"padding-bottom", "background-color"}


def _parts(nodes, css, start):
    roots = [i for i, n in enumerate(nodes[start:], start) if n["parent"] == -1]
    for i, j in zip(roots, [*roots[1:], len(nodes)], strict=True):
        yield backdrop._slice(nodes, i, j, 0), css[i:j]


def _line(nodes, css):
    em = reference.length(css[0].get("font-size", "0px"))
    if (len(nodes) < 5 or em <= 0 or any(n["tag"] != "div" for n in nodes) or
            any(s.get("font-family") != "Ahem" or s.get("font-size") != css[0]["font-size"] or
                s.get("font-size") != s.get("line-height") for s in css)):
        raise ValueError("expected a one-em Ahem line")
    table = css[0].get("display") == "table"
    flex = css[1].get("display") == "inline-flex"
    i = 3 if table else 2
    if (css[0].keys()-FONT-{"display", "margin-bottom"} or
            css[0].get("display") not in (None, "table") or
            any(s.keys()-FONT-{"display", "baseline-source"} for s in css[1:i]) or
            nodes[i-1]["text"].strip(reference.SPACE) or nodes[i]["text"].strip(reference.SPACE) or
            nodes[i]["parent"] != i-1 or any(n["parent"] != 0 for n in nodes[1:i])):
        raise ValueError("unexpected inline host")
    if table:
        if (nodes[0]["text"].strip(reference.SPACE) or nodes[1]["text"] != "X" or
                any(s.get("display") != "table-cell" for s in css[1:i])):
            raise ValueError("expected two table baseline cells")
    elif (css[1].get("display") not in ("inline-block", "inline-flex") or
          nodes[0]["text"] != "XX" or nodes[0].get("offsets") != [1]):
        raise ValueError("expected matching inline letters")
    if flex and (nodes[-1]["text"] != "X" or nodes[-1]["parent"] != 1 or css[-1].keys()-FONT-{"padding-top"}):
        raise ValueError("unexpected trailing flex item")
    # CSS Inline 3: auto selects last only on inline-block. CSS Align
    # §9.1 passes the chosen set through the block's sole in-flow child.
    # An inline-flex last baseline would instead involve its trailing item.
    source = css[1].get("baseline-source", "auto")
    if (source not in ("auto", "first", "last") or (flex and source == "last") or
            (table and any("baseline-source" in s for s in css[1:i]))):
        raise ValueError("unsupported baseline source for this host")
    last = source == "last" or (source == "auto" and css[1]["display"] == "inline-block")
    stop = len(nodes)-int(flex)
    if any(n["parent"] != i for n in nodes[i+1:stop]):
        raise ValueError("expected direct block children")
    context = [(n["tag"], n["parent"], n["attrs"], n["text"], s)
               for j, (n, s) in enumerate(zip(nodes, css, strict=True)) if j < i or j >= stop]
    return i, stop, em, context, last


def _control(nodes, css, em):
    frame = css[0]
    if frame.keys()-FRAME-{"position", "width", "height"} or frame.get("position") != "relative":
        raise ValueError("expected a sized relative block")
    w = reference.length(frame.get("width", "0px"))
    border = [reference.length(frame.get("border-"+d+"-width", "0px")) for d in reference.SIDES]
    h = reference.length(frame.get("height", "0px"))+sum(border[::2])+reference.length(frame.get("padding-bottom", "0px"))
    if w <= 0 or h <= 0 or any(border[1:]):
        raise ValueError("unexpected control frame")
    paint = reference.frame(frame, 0, 0, w, h, border)
    absolute, baseline = [], None
    for n, s in zip(nodes[1:], css[1:], strict=True):
        fixed = s.get("position") == "absolute"
        if fixed:
            if s.keys()-FONT-{"position", "width", "height", "left", "top", "background-color"}:
                raise ValueError("unsupported positioned control")
            x, y = (reference.length(s.get(key, "0px")) for key in ("left", "top"))
        else:
            if baseline is not None or s.keys()-FONT-{"padding-top", "margin-left"}:
                raise ValueError("expected a single normal-flow line")
            x, y = (reference.length(s.get(key, "0px")) for key in ("margin-left", "padding-top"))
            baseline = border[0]+y+.8*em
        dest = absolute if fixed else paint
        y += border[0]
        if n["text"] == "X" and not s.keys() & {"width", "height", "background-color"}:
            dest.append([x, y, em, em, 0, 0, 0])
        elif not n["text"] and fixed and {"width", "height", "background-color"} <= s.keys():
            dest.extend(reference.frame(s, x, y, reference.length(s["width"]), reference.length(s["height"]), [0]*4))
        else:
            raise ValueError("unexpected baseline reference child")
    if baseline is None:
        raise ValueError("no baseline-exporting line")
    return [w, h, baseline], paint+absolute


def requests(doc, styles, target, css, name):
    nodes, ref = doc["nodes"], target["nodes"]
    a, start = caption(nodes, styles)
    b, first = caption(ref, css)
    if a != b:
        raise ValueError("different baseline captions")
    rows = []
    for (ns, ss), (control, other) in zip(_parts(nodes, styles, start), _parts(ref, css, first), strict=True):
        i, end, em, context, last = _line(ns, ss)
        j, stop, _, expected, ref_last = _line(control, other)
        if (context != expected or last != ref_last or ss[i].get("display") != "grid" or
                ss[i].keys()-FRAME-{"display", "grid-template-columns"} or
                not re.fullmatch(r"\d+px(?: \d+px)*", ss[i].get("grid-template-columns", ""))):
            raise ValueError("mismatched baseline host or indefinite tracks")
        tree = [dict(n, parent=-1 if k == i else 0) for k, n in enumerate(ns[i:end], i)]
        row = diagram.request(tree, ss[i:end], 0)
        row["context"].pop("width", None)  # shrink-to-fit the fixed tracks
        if last:
            row["context"]["last_line"] = True
        frame, ink = _control(control[j:stop], other[j:stop], em)
        rows.append(row | dict(property="grid-panel", expected_frame=frame, expected_rectangles=ink,
                               panel_index=len(rows), reference=name))
    if not rows:
        raise ValueError("no exported baseline panels")
    return rows
