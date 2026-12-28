"""Check inline Grid exports, including the atomic box's advance and baseline."""
from . import boxes, diagram, glyph_paint, reference
from .layout_scroll_frames import CLASSIC, SCROLL
from .parsing_cases import case
from .reftest_header import caption

SIDES = reference.SIDES
SIZES = {"width", "height"}
MARGINS = {"margin-top", "margin-bottom"}
FRAME = reference.BORDER | {"padding-"+s for s in SIDES} | MARGINS | {"selected", "background-color"}


def _side(nodes, css, control):
    head, i = caption(nodes, css)
    context = {"writing-mode": "vertical-lr", "text-orientation": "sideways", "selected": True}
    text = nodes[-1]["text"]
    if (not head or [n["parent"] for n in nodes[i:]] != ([-1, i] if control else [-1, i, i+1]) or
            any(n["tag"] != "div" for n in nodes[i:]) or css[i] != context or
            not text.isascii() or not text.isalpha() or not nodes[i]["text"].strip() or
            css[-1].keys() != context.keys() | SIZES | {"background-color"} | ({"display"} if control else set()) or
            not context.items() <= css[-1].items() or control and css[-1]["display"] != "inline-block" or
            not control and (nodes[i+1]["text"].strip() or css[i+1] != context | {"display": "inline-grid"})):
        raise ValueError("unexpected sideways line or writing mode")
    label = glyph_paint.label(text, {}) | boxes.dimensions(css[-1]) | dict(vertical=True, sideways=True)
    diagram.put_color(label, "fill", reference.color(css[-1]["background-color"]))
    if "fill_r" not in label or any(label.get(k, 0) <= 0 for k in SIZES):
        raise ValueError("expected a painted, definite sideways text box")
    host = head, nodes[i]["text"], nodes[i].get("offsets")
    row = case(nodes[i+1]["line"], "reftest", "" if control else boxes.template(css[i+1]),
               "alignment-line", context=dict(inline_block=control), children=[label])
    return host, row


def sideways(nodes, css, ref, other, name):
    context, a = _side(nodes, css, False)
    host, b = _side(ref, other, True)
    if context != host:
        raise ValueError("different surrounding text or word positions")
    return [a | dict(reference=name, reference_case=b, label_panel=True)]


def _edges(s, pattern):
    return [reference.length(s.get(pattern.format(k), "0px")) for k in SIDES]


def _reference(root, child):
    # A single flex:1 box (or flex-shrink:1, min-width:0) fills the
    # available main size. Stretch applies to its outer cross size.
    if root.keys()-FRAME-SIZES-{"display"}:
        raise ValueError("unsupported flex reference")
    if child:
        grow = {"flex-grow": "1", "flex-basis": "0%"}
        if (child.keys()-FRAME-grow.keys()-SCROLL.keys()-{"min-width", "min-height", "width"} or
                child.get("min-width") != "0px" or child.get("min-height") != "0px" or
                not (grow.items() <= child.items() and "width" not in child or
                     not grow.keys() & child.keys() and "width" in root and
                     reference.length(child.get("width", "0px")) >= reference.length(root["width"]))):
            raise ValueError("expected a single filling flex item")
    cb, cp, cm = [_edges(child, p) for p in ("border-{}-width", "padding-{}", "margin-{}")]
    rb, rp = [_edges(root, p) for p in ("border-{}-width", "padding-{}")]
    natural = [sum(sum(v[i::2]) for v in (cb, cp, cm)) for i in (1, 0)]
    w, h = (reference.length(root[k]) if k in root else n for k, n in zip(("width", "height"), natural))
    if w < natural[0] or h < natural[1]:
        raise ValueError("flex item exceeds available space")
    width, height = w+sum(rb[1::2])+sum(rp[1::2]), h+sum(rb[::2])+sum(rp[::2])
    rects = reference.frame(root, 0, 0, width, height, rb)
    baseline = height
    if child:
        x, y = rb[3]+rp[3], rb[0]+rp[0]
        rects.extend(reference.frame(child, x, y+cm[0], w, h-sum(cm), cb))
        baseline = y+h-cm[2]  # synthesize from the item's lower border edge
    return [width, height, baseline], rects


def _frame(n, test, ref, item, flex):
    if (test.keys()-FRAME-{"grid-template-columns", "grid-template-rows", "grid-auto-flow", "display"} or
            item.keys()-FRAME-SCROLL.keys() or test.get("grid-auto-flow") != "column" or
            any(test.get(k) != ref.get(k) for k in MARGINS)):
        raise ValueError("unsupported Grid baseline frame")
    scroller = SCROLL.items() <= item.items()
    if scroller:
        # Equal empty scrollports with identical borders, padding and
        # forced bars. Matching the viewport border box and its baseline
        # also fixes both scrollbar rectangles; no content can scroll.
        if (not SCROLL.items() <= flex.items() or any(item.get(k) != flex.get(k) for k in FRAME) or
                not SIZES <= ref.keys()):
            raise ValueError("different scrollports")
    elif (item.keys() | flex.keys()) & SCROLL.keys():
        raise ValueError("unexpected overflow")
    ctx = boxes.dimensions({k: v for k, v in test.items() if k not in MARGINS}, root=True)
    diagram.stroke(ctx, test, True)
    diagram.put_color(ctx, "fill", reference.color(test.get("background-color", "transparent")))
    children = []
    if item:
        b = boxes.dimensions({k: v for k, v in item.items() if k not in SCROLL})
        if scroller:
            b.update(**CLASSIC, scrollable_x=True, scrollable_y=True)
        diagram.stroke(b, item, False)
        diagram.put_color(b, "fill", reference.color(item.get("background-color", "transparent")))
        children.append(b)
    frame, ink = _reference(ref, flex)
    return case(n["line"], "reftest", boxes.template(test), "grid-panel", context=ctx, children=children,
                expected_frame=frame, expected_rectangles=ink)


def _anonymous(n, test, ref):
    text = n["text"].strip(reference.SPACE)
    if (not text.isascii() or not text.isalpha() or
            test.keys()-{"grid-auto-flow"} != ref.keys() or
            ref.keys() != {"display", "padding-top", "height", "margin-top", "background-color", "selected"} or
            test.get("margin-top") != ref["margin-top"]):
        raise ValueError("unsupported anonymous flex reference")
    def line(style, flex):
        ctx = boxes.dimensions({k: v for k, v in style.items() if k not in MARGINS}, root=True)
        diagram.put_color(ctx, "fill", reference.color(style["background-color"]))
        return case(n["line"], "reftest", "" if flex else boxes.template(style), "alignment-line",
                    context=ctx | dict(flex_line=flex), children=[glyph_paint.label(text, {})])
    return line(test, False) | dict(reference_case=line(ref, True), label_panel=True)


def horizontal(nodes, styles, ref, other, name):
    rows = []
    for i, (n, s, r, t) in enumerate(zip(nodes, styles, ref, other, strict=True)):
        if (n["tag"] != "div" or r["tag"] != "div" or n["parent"] != r["parent"] or
                n.get("offsets") != r.get("offsets") or n["text"] != r["text"]):
            raise ValueError("different words, spacing or topology around baseline boxes")
        display = s.get("display")
        if n["parent"] == -1:
            if s != t or s != {"selected": True} or not n["text"].strip():
                raise ValueError("different line context")
        elif display == "inline-block":
            if s != t or s.keys()-FRAME-{"display"} or n["text"].strip() or nodes[n["parent"]]["parent"] != -1:
                raise ValueError("different inline-block contexts")
        elif display in ("grid", "inline-grid"):
            direct = [j for j, node in enumerate(nodes) if node["parent"] == i]
            if (len(direct) > 1 or t.get("display") != display.replace("grid", "flex") or
                    (display == "grid") != (styles[n["parent"]].get("display") == "inline-block")):
                raise ValueError("unexpected inline frame")
            if n["text"].strip():
                if direct or display != "grid":
                    raise ValueError("mixed anonymous grid content")
                row = _anonymous(n, s, t)
            else:
                item, flex = (styles[direct[0]], other[direct[0]]) if direct else ({}, {})
                row = _frame(n, s, t, item, flex)
            rows.append(row | dict(reference=name, panel_index=len(rows)))
        elif styles[n["parent"]].get("display") != "grid" or n["text"]:
            raise ValueError("expected an empty Grid item")
    return rows
