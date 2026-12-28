"""Forced scrollbars: pair each Grid with a separate full-size Ahem block."""
from . import boxes, diagram, reference
from .parsing_cases import case
from .scroll_paint import DX, DY, options

MARGINS = {"margin-" + side: "10px" for side in reference.SIDES}
FONT = {"font-size": "10px", "line-height": "10px", "font-family": "Ahem", "selected": True}
HEADER = {"font-size": "24px", "font-weight": "700", "margin-top": "19.92px",
          "margin-bottom": "19.92px", "selected": True}
FLOAT = {"float": "left", "width": "350px", "selected": True}


def _panels(nodes, styles, first, native):
    if len(nodes)-first != 28 or any("image" in n for n in nodes[first:]):
        raise ValueError("expected two complete text columns")
    for col, direction in enumerate(("ltr", "rtl")):
        i = first+14*col
        outer, heading = nodes[i:i+2]
        if (outer["tag"] != "div" or outer["parent"] != -1 or outer["text"].strip(reference.SPACE)
                or styles[i] != FLOAT or heading["tag"] != "h2" or heading["parent"] != i
                or heading["text"] != "direction: "+direction+";" or styles[i+1] != HEADER):
            raise ValueError("unsupported scroll column heading or float")
        for k in range(i+2, i+14, 2):
            node, word = nodes[k:k+2]
            root, leaf = styles[k:k+2]
            if (node["tag"] != "div" or node["parent"] != i or node["text"].strip(reference.SPACE)
                    or word["tag"] != "div" or word["parent"] != k or word["text"] != "item"):
                raise ValueError("unexpected Ahem scroll item")
            font = dict(FONT)
            if direction == "rtl":
                font.update(direction="rtl")
            if "writing-mode" in root:
                if root["writing-mode"] not in ("vertical-lr", "vertical-rl"):
                    raise ValueError("unsupported scroll axis")
                font["writing-mode"] = root["writing-mode"]
            parent = font | MARGINS | ({"display": "grid"} if native else {})
            child = font | ({} if native else {"width": "100%", "height": "100%"})
            overflow = (root.get("overflow-x"), root.get("overflow-y"))
            if (root.keys() - parent.keys() - {"overflow-x", "overflow-y", "width", "height", "background-color"}
                    or any(root.get(k) != v for k, v in parent.items())
                    or ("width" in root) != ("height" in root)
                    or leaf.keys() != child.keys() | {"background-color"}
                    or any(leaf.get(k) != v for k, v in child.items())
                    or not all(reference.color(s.get("background-color", "transparent")) for s in (root, leaf))
                    or "scroll" not in overflow or set(overflow) - {"scroll", "auto"}):
                raise ValueError("expected a forced scrollbar and single inherited word")
            yield node, root, word, leaf


def _block(node, style, word, leaf):
    # The reference uses a 100%-sized block, not Grid tracks. Orthogonal
    # auto dimensions shrink to the single unbreakable inline run.
    mode = style.get("writing-mode")
    rtl = style.get("direction") == "rtl"
    em = reference.length(leaf["font-size"])
    advance = len(word["text"])*em
    u, v = (em, advance) if mode else (advance, em)
    x, y = (style["overflow-"+axis] == "scroll" for axis in "xy")
    if "width" in style:
        w, h = (reference.length(style[k]) for k in ("width", "height"))
        x, y = x or u > w-DX*y, y or v > h-DY*x
    else:
        w = u+DX*y if mode else reference.length(FLOAT["width"])-2*reference.length(style["margin-left"])
        h = v+DY*x
    cw, ch = w-DX*y, h-DY*x
    if cw < em or ch < em:
        raise ValueError("reference does not fit an Ahem cell")
    left = DX if y and not mode and rtl else 0
    frame = [w, h, left, 0, cw, ch, max(cw, u), max(ch, v), x, y, 0, 0, 0]
    paint = reference.frame(style, left, 0, cw, ch, [0]*4) + reference.frame(leaf, left, 0, cw, ch, [0]*4)
    dx = max(0, cw-u) if mode == "vertical-rl" or (not mode and rtl) else 0
    dy = max(0, ch-v) if mode and rtl else 0
    paint.append([left+dx, dy, min(cw, u), min(ch, v), 0, 0, 0])
    return dict(expected_frame=frame, expected_rectangles=paint)


def _grid(node, style, word, leaf):
    root = dict(style)
    bars = options(root)
    context = boxes.root_box(root, FLOAT) | bars
    diagram.decorate(node, {k: v for k, v in root.items() if k not in MARGINS}, context, True)
    child = boxes.dimensions(leaf) | boxes.text_run(word["text"], leaf)
    child.update(rtl_word=leaf.get("direction") == "rtl")
    diagram.decorate(word, {k: v for k, v in leaf.items() if k != "direction"}, child, False)
    return case(node["line"], "reftest", boxes.template(root), context=context, children=[child])


def requests(nodes, styles, i, ref, css, j):
    test = _panels(nodes, styles, i, True)
    target = _panels(ref, css, j, False)
    return [_grid(*a) | _block(*b) for a, b in zip(test, target, strict=True)]
