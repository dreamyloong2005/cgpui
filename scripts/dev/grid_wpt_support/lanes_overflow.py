"""Paired scrollports; only native Grid lays out children and clamps offsets."""
from hashlib import sha256
import math
import re

from . import boxes, diagram, glyph_paint, lanes_visual_paint, protocol
from .glyph_partition import PIXELS
from .lanes_overflow_source import PATH

DRAFT = {"grid-lanes-direction", "fit-tolerance"}
POLICY = {"auto": 0, "scroll": 1, "hidden": 2, "clip": 2}
TEXT = {"font-size", "line-height", "font-family"}
ITEM = TEXT | {"direction", "selected", "width", "height", "grid-row-start", "grid-column-start",
               "background-color", "text-decoration-line"}


def _frames(nodes, styles, lane):
    roots = [i for i, n in enumerate(nodes) if n["parent"] == -1]
    for i, end in zip(roots, [*roots[1:], len(nodes)], strict=True):
        root, s = nodes[i], styles[i]
        display = s.get("display", "")
        inline = display.startswith("inline-")
        if (display.removeprefix("inline-") != ("grid-lanes" if lane else "grid") or
                (inline and s.get("vertical-align") != "top") or root["text"].strip() or
                s.get("float") not in (None, "left") or "width" not in s or end == i+1 or
                any(n["tag"] != "div" for n in nodes[i:end])):
            raise ValueError("unexpected overflow panel flow")
        tree = [root]
        fields = DRAFT | {"overflow-x", "overflow-y", "float", "vertical-align"}
        fixed = {k: v for k, v in s.items() if k not in boxes.GRID | DRAFT | {"overflow-x", "overflow-y"}}
        if fixed.keys() - TEXT - {"width", "height", "background-color", "selected", "vertical-align",
                                  "float", "margin-right", "margin-bottom"} - {
                k for k in s if k.startswith(("border-", "padding-"))}:
            raise ValueError("unsupported scroll frame decoration")
        frame = {k: v for k, v in s.items() if k not in fields and not k.startswith(("border-", "margin-"))}
        sheet = [dict(frame, display="grid")]
        lines = []
        for n, style in zip(nodes[i+1:end], styles[i+1:end], strict=True):
            if (n["parent"] != i or not re.fullmatch("[A-F]?", n["text"]) or style.keys() - ITEM or
                    style.get("text-decoration-line") not in (None, "underline")):
                raise ValueError("unexpected overflow item")
            css = dict(style)
            lines.append(css.pop("text-decoration-line", None))
            if style.get("font-family") == "Ahem":
                css.setdefault("line-height", style.get("font-size", "16px"))
            sheet.append(css)
            tree.append(dict(n, parent=0))
        row = diagram.request(tree, sheet, 0)
        for box, underline in zip(row["children"], lines, strict=True):
            if underline:
                box["underline"] = True
        row.update(property="lane-overflow", declarations=boxes.declarations(s, boxes.GRID | DRAFT))
        context = row["context"]
        if lane:
            context["grid_profile"] = 1
        x, y = root.get("scroll", (0, 0))
        modes = [s.get("overflow-"+k, "visible") for k in "xy"]
        if modes == ["visible", "visible"] and not (x or y):
            context.update(visible=True)
        elif all(m in POLICY for m in modes) and ("clip" not in modes or "auto" in modes):
            # CSS Overflow 3 §3.1: clip computes to hidden beside auto.
            context.update(overflow_x=POLICY[modes[0]], overflow_y=POLICY[modes[1]], scroll_left=x, scroll_top=y)
        else:
            raise ValueError("unsupported mixed overflow")
        yield row, (fixed, inline, root.get("space_before"), context.get("visible"))


def requests(nodes, styles, ref, css, name):
    rows = []
    for i, ((a, left), (b, right)) in enumerate(zip(_frames(nodes, styles, True), _frames(ref, css, False),
                                                    strict=True)):
        if left != right:
            raise ValueError("different stationary scrollbar frame")
        # Exercise an overlay host and the conventional 15px classic
        # scrollbars. CSSOM offsets from the match script stay unchanged.
        for bar in (0, 15):
            row = a | dict(context=dict(a["context"], bar_width=bar, bar_height=bar))
            target = b | dict(context=dict(b["context"], bar_width=bar, bar_height=bar))
            rows.append(row | dict(panel_index=i, reference=name, reference_case=target))
    return rows


def _snapshot(case, value):
    metrics, paint = value.split(" : ")
    raw = tuple(map(float, metrics.split()))
    if not all(map(math.isfinite, raw)) or len(raw) != 12:
        raise ValueError("invalid native scroll metrics")
    width, height, x, y, w, h, horizontal, vertical, sx, sy, dx, dy = raw
    ctx = case["context"]
    bar = ctx["bar_width"]
    if (min(w, h) <= 0 or horizontal not in (0, 1) or vertical not in (0, 1) or
            width != w+vertical*bar or height != h+horizontal*bar or
            x not in (0, width-w) or y or not 0 <= dx <= sx-w or not 0 <= dy <= sy-h):
        raise ValueError("inconsistent native scroll snapshot")
    atoms = lanes_visual_paint._atoms(case, paint, minimum=2)
    expected = sum(1 + ("glyph_r" in b) + bool(b.get("underline")) for b in case["children"])
    if (sum(mask is None for _, _, mask in atoms) != expected or
            not any(l < x+w and t < y+h and l+a > x and t+b > y for (l, t, a, b), _, _ in atoms)):
        raise ValueError("incomplete scroll paint")
    # Hidden axes expose no thumb. Compare all ink, even outside the
    # shared clip; a script changing a hidden scroll still changes ink.
    return (raw[:8], (sx, dx) if horizontal else None, (sy, dy) if vertical else None), atoms


def _pixel_error(case, value, target, reference, clip):
    """Diagnose integer viewport paint differences, without waiving any mismatch."""
    x, y, w, h = map(int, clip)
    if min(x, y) < 0 or x+w > glyph_paint.WIDTH or y+h > glyph_paint.HEIGHT:
        return {}
    def render(row, data):
        return glyph_paint._render(row, data.split(" : ")[1], PIXELS)[0]
    a, b = render(case, value), render(target, reference)
    count, first = 0, None
    for j in range(y, y+h):
        for i in range(x, x+w):
            pos = 3 * (j*glyph_paint.WIDTH+i)
            got, expected = a[pos:pos+3], b[pos:pos+3]
            if got != expected:
                count += 1
                first = first or dict(x=i, y=j, actual=list(got), expected=list(expected))
    return dict(differing_pixels=count, first_difference=first)


def compare(case, value, references):
    target = case.get("reference_case")
    if (not target or len(references) != 1 or references[0][0] != "ok" or
            protocol.request(0, target) == protocol.request(0, case)):
        return dict(status="failed", error="missing independent scroll reference")
    try:
        a, left = _snapshot(case, value)
        b, right = _snapshot(target, references[0][1])
    except (ValueError, IndexError, OverflowError) as error:
        return dict(status="failed", error=f"invalid overflow paint: {error}")
    info = dict(comparison="native viewport, scrollbar ranges and translated fills and masks",
                actual=a, expected=b, actual_sha256=sha256(value.encode()).hexdigest(),
                reference_sha256=sha256(references[0][1].encode()).hexdigest())
    if a != b:
        return info | dict(status="failed", error="different scroll metrics")
    if not lanes_visual_paint._same(left, right):
        if (not case["context"].get("visible") and all(v.is_integer() for v in a[0]) and
                all(v.is_integer() for rect, _, _ in left+right for v in rect)):
            info.update(_pixel_error(case, value, target, references[0][1], a[0][2:6]))
        return info | dict(status="failed", error="different scroll paint")
    return info | dict(status="passed", differing_pixels=0)
