"""Content-sized Grid with masked, multicolor item borders vs wrapping floats."""
from . import boxes, diagram, reference
from .alignment_inline import _edges
from .parsing_cases import case
from .reftest_header import caption

PADDING = {"padding-"+s for s in reference.SIDES}
MARGINS = {"margin-"+s for s in reference.SIDES}
BOX = reference.BORDER | {"selected", "width", "height"}


def _floats(styles):
    root = styles[0]
    if root.keys()-BOX-PADDING:
        raise ValueError("unsupported float parent")
    w, h = (reference.length(root.get(k, "0px")) for k in ("width", "height"))
    b = _edges(root, "border-{}-width")
    inset = [a+p for a, p in zip(b, _edges(root, "padding-{}"))]
    frame = [w+sum(inset[1::2]), h+sum(inset[::2])]
    paint = reference.frame(root, 0, 0, *frame, b)
    x = y = advance = 0
    for s in styles[1:]:
        if s.keys()-BOX-{"float", "margin-left", "margin-top"} or s.get("float") != "left":
            raise ValueError("unexpected float style")
        edges = _edges(s, "border-{}-width")
        top, _, _, left = _edges(s, "margin-{}")
        width = reference.length(s.get("width", "0px")) + sum(edges[1::2])
        height = reference.length(s.get("height", "0px")) + sum(edges[::2])
        if x+left+width > w:
            x, y, advance = 0, y+advance, 0
        if (min(left, top) < 0 or x+left+width > w or y+top+height > h or
                advance and advance != height+top):
            raise ValueError("irregular or overflowing float row")
        paint.extend(reference.frame(s, inset[3]+x+left, inset[0]+y+top, width, height, edges))
        advance = height+top
        x += left+width
    return frame, paint


def request(nodes, styles, ref, css, name):
    head, i = caption(nodes, styles)
    other, j = caption(ref, css)
    parent, mask = styles[i], styles[-1]
    if (not head or head != other or [n["parent"] for n in nodes[i:]] != [-1]+[i]*5 or
            [n["parent"] for n in ref[j:]] != [-1]+[j]*4 or nodes[-1]["tag"] != "span" or
            any(n["text"].strip() or n["tag"] != "div" for n in nodes[i:-1]+ref[j:]) or nodes[-1]["text"] or
            parent.get("float") != "left" or parent.get("display") != "grid" or
            parent.get("position") != "relative" or
            parent.keys()-reference.BORDER-PADDING-{"selected", "position", "float", "display", "column-gap",
                                                     "row-gap", "grid-template-columns", "grid-template-rows"} or
            mask.get("position") != "absolute" or mask.keys()-reference.BORDER-{"position", "selected", *reference.SIDES}):
        raise ValueError("unexpected floated Grid or mask")
    ctx = boxes.root_box(parent, {})
    ctx.pop("available_width", None)  # max-content float; verify this fits the viewport
    diagram.stroke(ctx, parent, True)
    leaves, colors = [], []
    for index, s in enumerate(styles[i+1:-1], 1):
        if (s.keys()-BOX-MARGINS or min(_edges(s, "border-{}-width")) <= 0 or
                any(s.get("border-"+d+"-style") != "solid" for d in reference.SIDES)):
            raise ValueError("expected solid bordered leaves")
        b = boxes.dimensions(s)
        if min(b.get("width", 0), b.get("height", 0)) <= 0:
            raise ValueError("indefinite float contribution")
        # Native Style has a single border color. Mark each post-layout
        # border box, then expand its four CSS edges before compositing.
        diagram.put_color(b, "fill", [index, 0, 0])
        colors.append([reference.color(s["border-"+d+"-color"]) for d in reference.SIDES])
        leaves.append(b)
    overlay = boxes.dimensions(mask)
    diagram.stroke(overlay, mask, False)
    frame, paint = _floats(css[j:])
    if not 0 < frame[0] <= 784:
        raise ValueError("float may shrink")
    return case(nodes[i]["line"], "reftest", boxes.template(parent), "grid-panel", context=ctx,
                children=leaves+[overlay], edge_colors=colors, expected_frame=frame, expected_rectangles=paint,
                reference=name)


def expand(row, paint):
    if len(paint) != 10 or len(row["edge_colors"]) != 4:
        raise ValueError("missing frame, item or mask")
    ink = paint[:4]
    for i, (x, y, w, h, *marker) in enumerate(paint[4:8]):
        if marker != [i+1, 0, 0]:
            raise ValueError("unexpected native item order")
        t, r, b, l = (row["children"][i]["padding_"+d] for d in reference.SIDES)
        colors = row["edge_colors"][i]
        edges = ((x, y, w, t), (x+w-r, y+t, r, h-t-b), (x, y+h-b, w, b), (x, y+t, l, h-t-b))
        for color, rect in zip(colors, edges, strict=True):
            if not color or min(rect[2:]) <= 0:
                raise ValueError("empty or transparent item edge")
            ink.append([*rect, *color])
        # A two-color diagonal join cannot be represented as rectangles.
        # Require each such corner to be completely covered by an opaque
        # later mask strip, measured from actual paint, not the reference.
        for a, cx, cw in ((1, x+w-r, r), (3, x, l)):
            for z, cy, ch in ((0, y, t), (2, y+h-b, b)):
                if colors[a] != colors[z] and not any(
                        u <= cx and v <= cy and u+dx >= cx+cw and v+dy >= cy+ch
                        for u, v, dx, dy, *_ in paint[8:]):
                    raise ValueError("uncovered multicolor corner")
    return ink+paint[8:]
