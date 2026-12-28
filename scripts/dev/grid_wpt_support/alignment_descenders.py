"""Ahem descent probes vs independently positioned inline-block controls."""
from . import alignment_exports, boxes, diagram, reference
from .parsing_cases import case

MARGINS = {"margin-"+s for s in reference.SIDES}
FONT = alignment_exports.FONT | {"color", "writing-mode"}
FRAME = alignment_exports.FONT | reference.BORDER | MARGINS | {"display", "vertical-align", "position", "width", "height"}
ITEM = FONT | reference.BORDER | {"position", "width", "height", *reference.SIDES}
BLACK = "rgb(0, 0, 0)"


def _panel(nodes, styles, control):
    root = styles[0]
    if (nodes[0]["tag"] != "div" or nodes[0]["text"].strip(reference.SPACE) or
            root.get("display") != ("inline-block" if control else "inline-grid") or
            root.get("vertical-align") != "top" or root.get("position") not in (None, "relative") or
            root.keys()-FRAME-(set() if control else {"grid-template-columns", "grid-template-rows"})):
        raise ValueError("unexpected baseline panel")
    margins = [reference.length(root.get(k, "0px")) for k in sorted(MARGINS)]
    if not all(n >= 0 and n.is_integer() for n in margins):
        raise ValueError("unsupported panel margins")
    fields = ITEM if control else ITEM | boxes.ITEM | {"align-content"}
    leaves = []
    for i, (n, s) in enumerate(zip(nodes[1:], styles[1:], strict=True), 1):
        if n["tag"] == "br":
            if (nodes[n["parent"]]["tag"] != "div" or n["parent"] <= 0 or n["text"] or
                    s.get("display") != "inline" or s.keys()-FONT-{"display"}-
                    {k for k in reference.BORDER if k.endswith("-color")} or
                    any(s.get(k) != styles[n["parent"]].get(k) for k in FONT)):
                raise ValueError("styled or misplaced hard break")
            continue
        text = [t.strip(reference.SPACE) for t in n["text"].split("\0")]
        if (n["parent"] != 0 or n["tag"] != "div" or s.keys()-fields or
                (text not in ([""], ["\xa0"]) and set(text) != {"p"}) or
                len(text)-1 != sum(child["parent"] == i for child in nodes) or
                s.get("font-family") != "Ahem" or s.get("font-size") != s.get("line-height") or
                reference.length(s.get("font-size", "0px")) <= 0 or
                s.get("writing-mode") not in (None, "vertical-rl") or
                s.get("position") not in (None, "absolute") or
                (s.get("position") == "absolute") != (root.get("position") == "relative") or
                control and s.get("position") != "absolute"):
            raise ValueError("expected isolated Ahem descenders, a nonbreaking space or a border")
        # The cascade diffs against a plain div. An omitted computed
        # border color is black, even on an orange text element.
        style = dict(s)
        colors = []
        for d in reference.SIDES:
            k = "border-"+d
            if k+"-width" in s:
                if s.get(k+"-style") != "solid":
                    raise ValueError("unsupported border")
                colors.append(reference.color(style.setdefault(k+"-color", BLACK)))
        if not colors or colors.count(colors[0]) != len(colors):
            raise ValueError("expected uniform item border color")
        leaves.append((style, text, colors[0]))
    if not leaves:
        raise ValueError("missing baseline items")
    return {k: v for k, v in root.items() if k not in MARGINS}, leaves, (margins, nodes[0].get("space_before"))


def _native(node, root, leaves):
    frame = boxes.root_box(root, {})
    diagram.stroke(frame, root, True)
    children = []
    for s, lines, border in leaves:
        b = boxes.dimensions(s)
        for key in ("writing-mode", "align-content"):
            if key in s:
                b["declarations"] += f";{key}:{s[key]}"
        if border:
            diagram.stroke(b, s, False)
        if lines[0]:
            # NBSP has the same full advance as 'p' but no ink.
            b.update(boxes.text_run("\0".join(lines).replace("\xa0", "X"), s))
            if lines[0] == "p":
                diagram.put_color(b, "glyph", reference.color(s.get("color", BLACK)))
                b["ahem_descender"] = True
        children.append(b)
    return case(node["line"], "reftest", boxes.template(root), "grid-panel", context=frame, children=children)


def _axis(s, size, first, last, room, natural):
    lo = reference.length(s.get(first, "0px"))
    hi = reference.length(s.get(last, "0px"))
    start, end = (reference.length(s.get("border-"+d+"-width", "0px")) for d in (first, last))
    if size in s:
        used = reference.length(s[size])
    elif first in s and last in s:
        used = max(0, room-lo-hi-start-end)
    else:
        used = natural
    outer = used + start + end
    return (room-hi-outer if first not in s and last in s else lo), outer, start, used


def _reference(root, leaves):
    w, h = (reference.length(root.get(k, "0px")) for k in ("width", "height"))
    edges = [reference.length(root.get("border-"+d+"-width", "0px")) for d in reference.SIDES]
    frame = [w+sum(edges[1::2]), h+sum(edges[::2])]
    paint = reference.frame(root, 0, 0, *frame, edges)
    if min(w, h) <= 0:
        raise ValueError("indefinite inline block")
    for s, lines, border in leaves:
        vertical = "writing-mode" in s
        em = reference.length(s["font-size"])
        a, b = (em, em*len(lines)) if lines[0] else (0, 0)
        x, width, dx, inner = _axis(s, "width", "left", "right", w, b if vertical else a)
        y, height, dy, _ = _axis(s, "height", "top", "bottom", h, a if vertical else b)
        x += edges[3]
        y += edges[0]
        if border:
            widths = [reference.length(s.get("border-"+d+"-width", "0px")) for d in reference.SIDES]
            paint.extend(reference.frame(s, x, y, width, height, widths))
        if lines[0] == "p":
            ink = reference.color(s.get("color", BLACK))
            for i in range(len(lines)):
                # Ahem U+0070 only paints the final fifth below the
                # alphabetic baseline. Sideways lines progress right-to-left.
                if vertical:
                    paint.append([x+dx+inner-em*(i+1), y+dy, em/5, em, *ink])
                else:
                    paint.append([x+dx, y+dy+(i+.8)*em, em, em/5, *ink])
    return frame, paint


def requests(nodes, css, i, ref, other, j, name):
    rows = []
    for (ns, ss), (rs, cs) in zip(alignment_exports._parts(nodes, css, i),
                                  alignment_exports._parts(ref, other, j), strict=True):
        if ns[0]["tag"] == "br":
            if rs[0]["tag"] != "br" or ss != cs or ss != [{"display": "inline", "selected": True}]:
                raise ValueError("different baseline line breaks")
            continue
        root, children, host = _panel(ns, ss, False)
        control, labels, match = _panel(rs, cs, True)
        if host != match:
            raise ValueError("different baseline line spacing")
        frame, paint = _reference(control, labels)
        row = _native(ns[0], root, children)
        rows.append(row | dict(reference=name, panel_index=len(rows), expected_frame=frame, expected_rectangles=paint))
    return rows
