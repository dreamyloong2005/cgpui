"""Compare empty atomic boxes in a verified identical paragraph flow.

Only their inner display differs. With fixed physical sizes and no children,
equality of outer metrics, inline baseline, and *all* local paint is stronger
than matching the portions left visible after positioning/overlap.
"""
import math

from . import boxes, cascade, diagram, protocol, reference, viewport
from .parsing_cases import case
from .reftest_sources import fixture_input

NAME = "grid-model/grid-empty-floating-positioned-and-inline-001.html"
REF = NAME.replace(".html", "-ref.html")
ROLES = {1: "left", 2: "right", 5: "absolute", 8: "inline"}


def _check(doc, styles):
    nodes = doc["nodes"]
    if (doc["images"] or not styles or styles[0].get("wrapper") != [{}, {}] or
            viewport.origin(styles, diagram=True) is not False or
            [n["tag"] for n in nodes] != ["p", "span", "span", "br", "p", "span", "p", "span", "span"] or
            [n["parent"] for n in nodes] != [-1, 0, 0, -1, -1, 4, -1, 6, 6] or
            any(n["tag"] != "p" and n["text"] or "has_comment" in n for n in nodes) or
            any(n["tag"] == "p" and s.keys() - {"selected", "margin-top", "margin-bottom"}
                for n, s in zip(nodes, styles, strict=True)) or
            styles[3] != {"display": "inline", "clear": "both", "selected": True} or
            styles[7].get("float") != "left" or set(styles[7]) != {
                "float", "selected", "width", "height", "background-color"}):
        raise ValueError("unexpected surrounding float flow")


def _box(node, s, role, test):
    ctx = {}
    display = ("inline-grid" if test else "inline-block") if role == "inline" else ("grid" if test else "block")
    match = {"display": display}
    if role in ("left", "right"):
        match.update(float=role)
    elif role == "absolute":
        match.update(position="absolute", right=s["right"])
        ctx.update(absolute=True, right=boxes.px(s["right"]))
    ink = reference.color(s["background-color"])
    if (s != match | {k: s[k] for k in ("width", "height", "background-color")} or not ink or
            any(not 0 < boxes.px(s[k]) <= 500 for k in ("width", "height"))):
        raise ValueError("unsupported empty Grid style")
    diagram.put_color(ctx, "fill", ink)
    ctx.update(width=boxes.px(s["width"]), height=boxes.px(s["height"]))
    return case(node["line"], "reftest", "display:"+display if test else "", "model-empty",
                context=ctx, underlying=role)


def requests(grid, ref, browser):
    if ref != REF:
        raise ValueError("unexpected empty Grid control")
    docs = [fixture_input(n, grid, False) for n in (NAME, REF)]
    a, b = cascade.computed_styles(docs, browser)
    _check(docs[0], a)
    _check(docs[1], b)
    rows = []
    for i, (node, other, s, t) in enumerate(zip(docs[0]["nodes"], docs[1]["nodes"], a, b, strict=True)):
        if (node["text"] != other["text"] or node.get("offsets") != other.get("offsets")
                or i not in ROLES and s != t):
            raise ValueError("different text, insertion point or external layout")
        if i not in ROLES:
            continue
        u, v = ({k: val for k, val in style.items() if k != "selected"} for style in (s, t))
        v.setdefault("display", "block")
        if (u.keys() != v.keys() or any(u[k] != v[k] for k in u if k != "display")
                or not {"width", "height", "background-color", "display"} <= u.keys()
                or i == 5 and "right" not in u):
            raise ValueError("different external geometry or positioning")
        row = _box(node, u, ROLES[i], True)
        rows.append(row | dict(reference=ref, reference_case=_box(other, v, ROLES[i], False)))
    return rows


def compare(row, data, refs):
    control = row.get("reference_case")
    if (not control or len(refs) != 1 or refs[0][0] != "ok" or protocol.request(0, row) == protocol.request(0, control)):
        return dict(status="failed", error="missing independent block control")
    try:
        for doc, text in ((row, data), (control, refs[0][1])):
            bounds, ink = text.split("|")
            width, height, baseline = map(float, bounds.split())
            values = list(map(float, ink.split()))
            c = doc["context"]
            if (not math.isfinite(width+height) or (width, height) != (c["width"], c["height"]) or
                    baseline != (height if doc["underlying"] == "inline" else -1) or
                    values != [0, 0, width, height, *(c["fill_"+k] for k in "rgb")]):
                raise ValueError
        if data != refs[0][1]:
            raise ValueError
    except ValueError:
        return dict(status="failed", actual=data, error="empty frame dimensions, baseline or paint differ")
    return dict(status="passed", actual=data, differing_pixels=0,
                comparison="identical outer flow, native frame, baseline and local paint")
